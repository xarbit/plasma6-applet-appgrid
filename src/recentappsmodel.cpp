/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "recentappsmodel.h"
#include "appactionid.h"

#include <algorithm>

RecentAppsModel::RecentAppsModel(QObject *parent)
    : AppIdsModel(parent)
{
}

void RecentAppsModel::setLaunchState(LaunchStateStore *state)
{
    if (m_state == state) {
        return;
    }
    if (m_state) {
        disconnect(m_state, nullptr, this, nullptr);
    }
    m_state = state;
    if (m_state) {
        connect(m_state, &LaunchStateStore::usageChanged, this, [this](bool recents) {
            if (recents) {
                refresh();
            }
        });
        connect(m_state, &LaunchStateStore::hiddenAppsChanged, this, &RecentAppsModel::refresh);
    }
    refresh();
    Q_EMIT launchStateChanged();
}

void RecentAppsModel::setLimit(int rows)
{
    rows = std::max(0, rows);
    if (m_limit == rows) {
        return;
    }
    m_limit = rows;
    refresh();
    Q_EMIT limitChanged();
}

void RecentAppsModel::setFavorites(AppGridFavoritesModel *model)
{
    if (m_favorites == model) {
        return;
    }
    if (m_favorites) {
        disconnect(m_favorites, nullptr, this, nullptr);
    }
    m_favorites = model;
    if (m_favorites) {
        // Any change to the favourites can change which recents show.
        connect(m_favorites, &QAbstractItemModel::rowsInserted, this, &RecentAppsModel::refresh);
        connect(m_favorites, &QAbstractItemModel::rowsRemoved, this, &RecentAppsModel::refresh);
        connect(m_favorites, &QAbstractItemModel::modelReset, this, &RecentAppsModel::refresh);
        connect(m_favorites, &QAbstractItemModel::dataChanged, this, &RecentAppsModel::refresh);
    }
    refresh();
    Q_EMIT favoritesChanged();
}

void RecentAppsModel::setHideFavorites(bool hide)
{
    if (m_hideFavorites == hide) {
        return;
    }
    m_hideFavorites = hide;
    refresh();
    Q_EMIT hideFavoritesChanged();
}

void RecentAppsModel::appsChanged()
{
    AppIdsModel::appsChanged();
    refresh();
}

void RecentAppsModel::refresh()
{
    // The row and the views' keyboard index both count this model, so an
    // app is either shown or absent, never an unseen slot. The store keeps
    // the full list: a momentarily empty app list cannot wipe the history,
    // and an app that comes back (reinstalled, unhidden) shows again.
    QStringList shown;
    if (m_state) {
        const QStringList hidden = m_state->hiddenApps();
        const AppGridFavoritesModel *leftOut = m_hideFavorites ? m_favorites.data() : nullptr;
        for (const QString &id : m_state->recentApps()) {
            if (m_limit > 0 && shown.size() >= m_limit) {
                break;
            }
            // A favourite's jump-list action is the favourite too (review
            // 2026-12-13, C5-GLM).
            const bool favorite = leftOut && (leftOut->isFavorite(id) || leftOut->isFavorite(AppActionId::parse(id).storageId));
            // A jump-list action of a hidden app is hidden too: the hidden
            // list holds bare app ids (review 2026-12-14, C2-DS).
            const bool isHidden = hidden.contains(id) || hidden.contains(AppActionId::parse(id).storageId);
            if (!isHidden && !fields().fields(id).name.isEmpty() && !favorite) {
                shown.append(id);
            }
        }
    }
    setIds(shown);
}
