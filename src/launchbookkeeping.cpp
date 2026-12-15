/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "launchbookkeeping.h"

#include <utility>

void LaunchBookkeeping::rebuildHiddenSet()
{
    m_hiddenSet = QSet<QString>(m_hidden.cbegin(), m_hidden.cend());
}

void LaunchBookkeeping::rebuildRecentSet()
{
    m_recentSet = QSet<QString>(m_recent.cbegin(), m_recent.cend());
}

bool LaunchBookkeeping::setHidden(const QStringList &list)
{
    if (m_hidden == list) {
        return false;
    }
    m_hidden = list;
    rebuildHiddenSet();
    return true;
}

bool LaunchBookkeeping::hide(const QString &sid)
{
    if (sid.isEmpty() || m_hiddenSet.contains(sid)) {
        return false;
    }
    m_hidden.append(sid);
    m_hiddenSet.insert(sid);
    return true;
}

bool LaunchBookkeeping::unhide(const QString &sid)
{
    if (!m_hiddenSet.remove(sid)) {
        return false;
    }
    m_hidden.removeOne(sid); // the set keeps m_hidden unique, so one is enough
    return true;
}

bool LaunchBookkeeping::setRecent(const QStringList &list)
{
    if (m_recent == list) {
        return false;
    }
    m_recent = list;
    rebuildRecentSet();
    return true;
}

bool LaunchBookkeeping::recordRecent(const QString &sid, int maxRecent)
{
    if (sid.isEmpty()) {
        return false;
    }
    m_recent.removeOne(sid); // recents stay unique, so one removal suffices
    m_recent.prepend(sid);
    while (m_recent.size() > maxRecent) {
        m_recent.removeLast();
    }
    rebuildRecentSet();
    return true;
}

QVariantMap LaunchBookkeeping::launchCountsMap() const
{
    QVariantMap map;
    for (auto it = m_launchCounts.cbegin(); it != m_launchCounts.cend(); ++it) {
        map.insert(it.key(), it.value());
    }
    return map;
}

bool LaunchBookkeeping::setLaunchCountsFromMap(const QVariantMap &map)
{
    QHash<QString, int> next;
    next.reserve(map.size());
    // A count of nothing is no count: the one rule for a loaded file and a
    // setter alike (review 2026-12-14 second round, C17-DS).
    for (auto it = map.cbegin(); it != map.cend(); ++it) {
        if (const int n = it.value().toInt(); n > 0) {
            next.insert(it.key(), n);
        }
    }
    if (next == m_launchCounts) {
        return false;
    }
    m_launchCounts = std::move(next);
    return true;
}
