/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "core/appgridcore.h"

#include "common/appgridfiles.h"
#include "state/configcleanup.h"
#include "state/configsync.h"

#include <KConfigGroup>
#include <KSharedConfig>

namespace
{
// A feature of the process (#243), there while a launcher holds it: the one
// held, or a new one from @p make. ponytail: a weak_ptr, as shared() - the
// last holder letting go takes it, and nothing of it runs (General -
// Enable/Disable Core Features).
template<class T, class Make>
std::shared_ptr<T> acquire(std::weak_ptr<T> &held, Make make)
{
    if (std::shared_ptr<T> feature = held.lock()) {
        return feature;
    }
    std::shared_ptr<T> feature = make();
    held = feature;
    return feature;
}
}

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
    return acquire(m_favorites, [this]() {
        return std::make_shared<FavoritesFeature>(&m_launchState);
    });
}

std::shared_ptr<AppUsageProvider> AppGridCore::usageHistory()
{
    return acquire(m_usageHistory, [this]() {
        return std::make_shared<AppUsageProvider>(m_activityScoped);
    });
}

std::shared_ptr<NewAppsTracker> AppGridCore::newApps()
{
    return acquire(m_newApps, [this]() {
        auto tracker = std::make_shared<NewAppsTracker>(std::make_unique<UsedAppsProvider>());
        tracker->refresh(m_appModel.storageIds());
        return tracker;
    });
}

void AppGridCore::setActivityScopingEnabled(bool enabled)
{
    m_activityScope.setEnabled(enabled);
    m_activityScoped = enabled;
    if (const std::shared_ptr<AppUsageProvider> history = m_usageHistory.lock()) {
        history->setActivityScoped(enabled);
    }
}
