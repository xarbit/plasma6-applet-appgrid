/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include "kastatsresources.h"

#include <QHash>
#include <QObject>
#include <QSet>
#include <QString>
#include <QStringList>

#include <memory>

/**
 * What the views know about how apps were used: which ever were (the "new
 * app" badge), how much lately (Most Used, search ranking) and which last
 * (the Recently Used row). KActivities is the one record (#242): every
 * launcher's launches are in it - AppGrid's own through notifyAccessed -
 * scored with decay. AppUsageProvider fills this from it; a test fills it
 * directly. Without kactivitymanagerd it stays empty, as in Kickoff.
 *
 * App ids are storage ids; an app counts under both its "org.kde." and
 * bare spelling (FrecencyScoring::otherKdeSpelling), a jump-list action
 * as its app.
 */
class AppUsage : public QObject
{
    Q_OBJECT

public:
    using QObject::QObject;

    /** True once @p storageId has any recorded use, in any activity. */
    [[nodiscard]] bool isUsed(const QString &storageId) const
    {
        return m_used.contains(storageId);
    }

    /** How much each app was used lately: higher is more. Empty without
     *  KActivities. */
    [[nodiscard]] const QHash<QString, int> &scores() const
    {
        return m_scores;
    }

    /** The apps used last, most recent first, each once. */
    [[nodiscard]] const QStringList &recent() const
    {
        return m_recent;
    }
    [[nodiscard]] bool isRecent(const QString &storageId) const
    {
        return m_recentSet.contains(storageId);
    }

    /** Read the scores again, before the launcher shows: sorted from the
     *  first frame, not while it is seen. */
    Q_INVOKABLE virtual void refresh();

    /** Forget @p storageId's use, as Kickoff's "Forget Application": out of
     *  the recents at once, of the scores from the next refresh(). */
    Q_INVOKABLE virtual void forget(const QString &storageId);
    /** Forget every app's use, as Kickoff's "Forget All Applications". */
    Q_INVOKABLE virtual void forgetAll();

    // Each announces a change only when it is one.
    void setUsed(QSet<QString> next);
    void setScores(QHash<QString, int> next);
    void setRecent(QStringList next);

Q_SIGNALS:
    void usedAppsChanged();
    void scoresChanged();
    void recentChanged();

private:
    QSet<QString> m_used;
    QHash<QString, int> m_scores;
    QStringList m_recent;
    QSet<QString> m_recentSet;
};

/**
 * AppUsage from KActivities over the "applications:" resources of every
 * agent. Which apps were ever used spans all activities; the scores and the
 * recents follow the activity setting (#242) - all of them, or the current
 * one (KActivities follows a switch itself).
 *
 * The used apps and the recents are live queries. The scores are read from
 * the database, not kept live: KAStats' ResultModel updates a used app's row
 * with the score of the one agent that reported it, not the sum over agents
 * its query reads - Dolphin, much used from the task manager, fell to the
 * bottom on its first launch from AppGrid (#242 hand test). Read when the
 * launcher opens and when the activity setting changes - never while it is
 * seen: kamd takes the launch that closed it in late, and a quick reopen
 * watched the grid reorder. A launch counts from the next open on.
 */
class AppUsageProvider : public AppUsage
{
    Q_OBJECT

public:
    explicit AppUsageProvider(QObject *parent = nullptr);
    ~AppUsageProvider() override;

    /** Scores and recents of the current activity only, not of all. */
    void setActivityScoped(bool scoped);
    /** Read the usage history - the recents and the scores - from
     *  KActivities, or not: off, neither query runs and both are empty
     *  (General - Features; AppGridCore::usageHistory()). Off at first. */
    void setHistoryEnabled(bool enabled);
    /** Read which apps were ever used (the new-app badge), or not: off,
     *  that query does not run and none counts as used. Off at first. */
    void setUsedEnabled(bool enabled);

    void refresh() override;
    void forget(const QString &storageId) override;
    void forgetAll() override;

private:
    void restartScoped();
    void readScores(); // refresh(), and when the history comes on

    bool m_scoped = false;
    // While the new-app badge is on (setUsedEnabled), else none.
    std::unique_ptr<KAStatsResources> m_usedQuery;
    // While the history is on (setHistoryEnabled), else none.
    std::unique_ptr<KAStatsResources> m_recentQuery;
    QStringList m_scoredResources; // best first, as last read
};
