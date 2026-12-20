/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "appgridcore.h"

#include "appgridfiles.h"
#include "configcleanup.h"
#include "configsync.h"

#include <KConfigGroup>
#include <KSharedConfig>

std::shared_ptr<AppGridCore> AppGridCore::shared()
{
    // ponytail: a weak_ptr, not a static instance - the core follows its
    // views, and plasmashell drops it with its last AppGrid widget.
    static std::weak_ptr<AppGridCore> alive;
    std::shared_ptr<AppGridCore> core = alive.lock();
    if (!core) {
        core.reset(new AppGridCore());
        alive = core;
    }
    return core;
}

AppGridCore::AppGridCore()
{
    // New-app badge: NewAppsTracker diffs the installed set against its persisted
    // baseline (Kickoff's model). Re-run the diff whenever the app list changes
    // (KSycoca → AppModel reset); the tracker also recomputes on its own when
    // KActivities usage changes.
    // Only while a launcher has the badge (newApps()).
    connect(&m_appModel, &QAbstractItemModel::modelReset, this, [this]() {
        if (const std::shared_ptr<NewAppsTracker> tracker = m_newApps.lock()) {
            tracker->refresh(m_appModel.storageIds());
        }
    });

    // Per-activity folders: the store scopes them to the activity ActivityScope
    // reports (none while per-activity favourites are off) and drops the layouts
    // of activities removed in Plasma.
    connect(&m_activityScope, &ActivityScope::activityChanged, &m_launchState, [this](const QString &activity) {
        m_launchState.setScope(activity, m_activityScope.isSettled());
    });
    connect(&m_activityScope, &ActivityScope::activitiesChanged, &m_launchState, &LaunchStateStore::pruneActivities);

    // One-time tidy of stale appgridrc keys older versions left behind (same
    // shared instance LaunchStateStore uses).
    const KSharedConfig::Ptr appgridrc = KSharedConfig::openConfig(AppGridFiles::config());
    KConfigGroup appgridGeneral = appgridrc->group(QStringLiteral("General"));
    ConfigCleanup::pruneObsoleteKeys(appgridGeneral);
    // A 2.0 pre-release kept the new-app baseline here too; it is state now.
    if (appgridrc->hasGroup(QStringLiteral("NewApps"))) {
        appgridrc->deleteGroup(QStringLiteral("NewApps"));
        ConfigSync::now(*appgridrc);
    }
    // The AppStream pool is NOT warmed here. Its metadata catalogs are large
    // (~25 MB, dominated by the Flatpak remote catalog the distro lookup leans on
    // when the OS catalog is sparse), so a session that never opens "Manage in
    // Discover" should never map them. It loads lazily on the first openInDiscover().
}

AppGridCore::~AppGridCore()
{
    // The members go before this object's QObject part: connections made
    // with this as their context would still fire while they are torn
    // down (review 2026-12-18). Cut them first.
    for (const QObject *member : std::initializer_list<const QObject *>{&m_appModel, &m_launchState, &m_activityScope}) {
        disconnect(member, nullptr, this, nullptr);
    }
}

std::shared_ptr<FavoritesFeature> AppGridCore::favorites()
{
    // ponytail: a weak_ptr, as shared() - the favourites follow the
    // launchers that have them on, across the process's widgets.
    std::shared_ptr<FavoritesFeature> favorites = m_favorites.lock();
    if (!favorites) {
        favorites = std::make_shared<FavoritesFeature>(&m_launchState);
        m_favorites = favorites;
    }
    return favorites;
}

std::shared_ptr<AppUsage> AppGridCore::usageHistory()
{
    // ponytail: a handle on m_usage, not an object of its own - the history
    // is two of its queries; the last handle gone turns them off.
    std::shared_ptr<AppUsage> history = m_usageHistory.lock();
    if (!history) {
        m_usage.setHistoryEnabled(true);
        history = std::shared_ptr<AppUsage>(&m_usage, [](AppUsage *usage) {
            static_cast<AppUsageProvider *>(usage)->setHistoryEnabled(false);
        });
        m_usageHistory = history;
    }
    return history;
}

std::shared_ptr<NewAppsTracker> AppGridCore::newApps()
{
    std::shared_ptr<NewAppsTracker> tracker = m_newApps.lock();
    if (!tracker) {
        m_usage.setUsedEnabled(true);
        tracker = std::shared_ptr<NewAppsTracker>(new NewAppsTracker(&m_usage), [this](NewAppsTracker *gone) {
            delete gone;
            m_usage.setUsedEnabled(false);
        });
        m_newApps = tracker;
        tracker->refresh(m_appModel.storageIds());
    }
    return tracker;
}

void AppGridCore::setActivityScopingEnabled(bool enabled)
{
    m_activityScope.setEnabled(enabled);
    m_usage.setActivityScoped(enabled);
}
