/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include <KSharedConfig>

#include <QDate>
#include <QHash>
#include <QObject>
#include <QSet>
#include <QStringList>

#include "usage/usedapps.h"

#include <memory>

/**
 * @brief Tracks which installed apps are "newly installed" for the new-app badge.
 *
 * Mirrors Kickoff (plasma-workspace RootModel::refreshNewlyInstalledApps): a
 * persisted baseline of every app ever seen plus a per-app FirstSeen date.
 * refresh() diffs the current install set against the baseline — an id absent
 * from a non-empty baseline is genuinely new and gets FirstSeen=today. The very
 * first run seeds the baseline with everything installed, so nothing flashes new.
 *
 * An app is new while FirstSeen is within the window AND it has no recorded
 * KActivities usage (UsedApps, which it owns). Launching it (which AppGrid broadcasts
 * to KActivities) drops it from the used-set's complement, clearing the badge
 * before the window even lapses — exactly Kickoff's resource-score clear.
 *
 * The baseline is state, not configuration: it lives in the state file
 * (~/.local/state/appgridstaterc, [NewApps]), written without Notify - it is
 * recomputed locally on every KSycoca change, and no other launcher needs to
 * hear of it.
 */
class NewAppsTracker : public QObject
{
    Q_OBJECT
public:
    /** Over @p usedApps, which it owns (null: none counts as used - a
     *  test); @p config defaults to the state file, a test gives its
     *  own. */
    explicit NewAppsTracker(std::unique_ptr<UsedApps> usedApps, const KSharedConfig::Ptr &config = {}, QObject *parent = nullptr);
    ~NewAppsTracker() override;

    /** Diff @p installedIds against the stored baseline, stamp newly-installed
     *  apps, prune the uninstalled/expired, and recompute the new-app set. */
    void refresh(const QStringList &installedIds);

    [[nodiscard]] QSet<QString> newApps() const
    {
        return m_new;
    }
    /** Forget every app seen, as if never run: the badge switched off
     *  (General - Enable/Disable Core Features). On again, the first
     *  refresh() counts what is installed then as seen - nothing flags
     *  (owner, 2026-12-20). */
    void forget();
    /** @p storageId was opened from AppGrid: no longer new, for good - as
     *  KActivities' use would say, which with the usage history off is not
     *  told (review 2026-12-20, S1). */
    void markOpened(const QString &storageId);

Q_SIGNALS:
    void newAppsChanged();

private:
    // Rebuild m_new from m_firstSeen minus the KActivities-used apps; emit on change.
    void recompute();

    std::unique_ptr<UsedApps> m_usedApps;
    KSharedConfig::Ptr m_config;
    QHash<QString, QDate> m_firstSeen; // storageId → first time we saw it installed
    QSet<QString> m_new;
};
