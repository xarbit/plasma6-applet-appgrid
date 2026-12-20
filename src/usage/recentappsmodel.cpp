/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "usage/recentappsmodel.h"
#include "usage/frecencyscoring.h"

#include <algorithm>

RecentAppsModel::RecentAppsModel(QObject *parent)
    : AppIdsModel(parent)
{
}

void RecentAppsModel::setUsage(AppUsage *source)
{
    if (m_usage == source) {
        return;
    }
    if (m_usage) {
        disconnect(m_usage, nullptr, this, nullptr);
    }
    m_usage = source;
    if (m_usage) {
        connect(m_usage, &AppUsage::recentChanged, this, &RecentAppsModel::refresh);
    }
    refresh();
    Q_EMIT usageChanged();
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
    // app is either shown or absent, never an unseen slot. KActivities keeps
    // the full history: an app that comes back (reinstalled, unhidden) shows
    // again.
    QStringList shown;
    if (m_usage) {
        const QStringList hidden = m_state ? m_state->hiddenApps() : QStringList();
        const AppGridFavoritesModel *leftOut = m_hideFavorites ? m_favorites.data() : nullptr;
        for (const QString &recorded : m_usage->recent()) {
            if (m_limit > 0 && shown.size() >= m_limit) {
                break;
            }
            // KActivities may hold the other spelling of a KDE app's id
            // ("kate.desktop" for "org.kde.kate.desktop"): the menu's is shown.
            const QString other = FrecencyScoring::otherKdeSpelling(recorded);
            const QString id = fields().fields(recorded).name.isEmpty() ? other : recorded;
            if (fields().fields(id).name.isEmpty() || hidden.contains(id) || shown.contains(id)) {
                continue;
            }
            if (leftOut && leftOut->isFavorite(id)) {
                continue;
            }
            shown.append(id);
        }
    }
    setIds(shown);
}
