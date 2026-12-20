/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include "common/kastatsresources.h"

#include <QObject>
#include <QSet>
#include <QString>

/**
 * Which apps were ever used, in any activity: what the new-app badge asks
 * (an app once opened is no longer new, Kickoff's resource-score clear).
 * UsedAppsProvider fills this from KActivities; a test fills it directly.
 * Without kactivitymanagerd it stays empty, as in Kickoff.
 *
 * Its own part, not the usage history's: it is the badge's, and runs only
 * with it (NewAppsTracker owns it).
 */
class UsedApps : public QObject
{
    Q_OBJECT

public:
    using QObject::QObject;

    /** True once @p storageId has any recorded use, in any activity. */
    [[nodiscard]] bool isUsed(const QString &storageId) const
    {
        return m_used.contains(storageId);
    }

    /** Announces a change only when it is one. */
    void setUsed(QSet<QString> next);

Q_SIGNALS:
    void usedAppsChanged();

private:
    QSet<QString> m_used;
};

/** UsedApps from KActivities: a live query, over every activity. */
class UsedAppsProvider : public UsedApps
{
    Q_OBJECT

public:
    explicit UsedAppsProvider(QObject *parent = nullptr);

private:
    KAStatsResources m_query;
};
