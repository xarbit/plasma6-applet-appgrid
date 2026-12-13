/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "recentappsmodel.h"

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
        connect(m_state, &LaunchStateStore::recentAppsChanged, this, &RecentAppsModel::refresh);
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
        for (const QString &id : m_state->recentApps()) {
            if (m_limit > 0 && shown.size() >= m_limit) {
                break;
            }
            if (!hidden.contains(id) && !fields().fields(id).name.isEmpty()) {
                shown.append(id);
            }
        }
    }
    setIds(shown);
}
