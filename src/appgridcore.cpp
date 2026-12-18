/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "appgridcore.h"

#include "appgridconstants.h"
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
    : m_newAppsTracker(&m_usage)
{
    // New-app badge: NewAppsTracker diffs the installed set against its persisted
    // baseline (Kickoff's model). Re-run the diff whenever the app list changes
    // (KSycoca → AppModel reset); the tracker also recomputes on its own when
    // KActivities usage changes.
    const auto onAppListChanged = [this]() {
        m_newAppsTracker.refresh(m_appModel.storageIds());
    };
    onAppListChanged();
    connect(&m_appModel, &QAbstractItemModel::modelReset, this, onAppListChanged);

    // Per-activity folders: the store scopes them to the activity ActivityScope
    // reports (none while per-activity favourites are off) and drops the layouts
    // of activities removed in Plasma.
    connect(&m_activityScope, &ActivityScope::activityChanged, &m_launchState, [this](const QString &activity) {
        m_launchState.setScope(activity, m_activityScope.isSettled());
    });
    connect(&m_activityScope, &ActivityScope::activitiesChanged, &m_launchState, &LaunchStateStore::pruneActivities);

    // The favourites (#18, #243): the store holds what KActivities lists and
    // how appgridrc arranges it, keyed as KActivities spells them. Each
    // source -> store is a plain read (a load, another launcher's save,
    // KActivities' list); store -> appgridrc happens only on
    // arrangementEdited, a user edit here. An incoming change is never
    // echoed back.
    m_favoritesStore.setMenuIdResolver(&AppGridFavoritesModel::menuIdOf);
    m_favoritesStore.setStoredArrangement(m_launchState.favoriteArrangement());
    // Every edit made on what is stored now: another launcher process may
    // have saved since (#243); favoriteArrangementChanged brings it in.
    m_favoritesStore.setFreshen([this]() {
        m_launchState.refresh();
    });
    const auto syncHidden = [this]() {
        m_favoritesStore.setHidden(m_launchState.hiddenApps());
    };
    syncHidden();
    connect(&m_launchState, &LaunchStateStore::hiddenAppsChanged, this, syncHidden);
    connect(&m_launchState, &LaunchStateStore::favoriteArrangementChanged, &m_favoritesStore, [this]() {
        m_favoritesStore.setStoredArrangement(m_launchState.favoriteArrangement());
    });
    // AppGrid's own KActivities order, as every KActivities client keeps one
    // (Kickoff, Kicker: a new one may start from it): the arrangement, flat,
    // one way (#243) - after the edit, on the next pass, once for a burst;
    // never inside the store's edit (review 2026-12-18).
    m_orderMirror.setSingleShot(true);
    m_orderMirror.setInterval(0);
    connect(&m_orderMirror, &QTimer::timeout, this, &AppGridCore::mirrorOrder);
    connect(&m_favoritesStore, &FavoritesStore::arrangementEdited, &m_launchState, [this]() {
        m_launchState.setFavoriteArrangement(m_favoritesStore.arrangement());
        m_orderMirror.start();
    });
    const auto syncMembers = [this]() {
        this->syncMembers();
    };
    connect(&m_favorites, &AppGridFavoritesModel::enabledChanged, this, syncMembers);
    connect(&m_favorites, &QAbstractItemModel::rowsInserted, this, syncMembers);
    connect(&m_favorites, &QAbstractItemModel::rowsRemoved, this, syncMembers);
    connect(&m_favorites, &QAbstractItemModel::rowsMoved, this, syncMembers);
    connect(&m_favorites, &QAbstractItemModel::modelReset, this, syncMembers);
    connect(&m_favorites, &QAbstractItemModel::layoutChanged, this, syncMembers);
    m_favorites.initForClient(QString(AppGrid::FavoritesClientId));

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
    // down - the KActivities model's last resets into a store already gone
    // (review 2026-12-18). Cut them first.
    for (const QObject *member : std::initializer_list<const QObject *>{&m_appModel, &m_launchState, &m_favorites, &m_activityScope, &m_newAppsTracker}) {
        disconnect(member, nullptr, this, nullptr);
    }
}

void AppGridCore::syncMembers()
{
    // KActivities' list, synchronously on every change, so an edit right
    // after an unfavourite already sees the shorter list - once KActivities
    // answers: before, an empty list says nothing, and the arrangement shows
    // as stored. Not while AppGrid moves its own rows (mirrorOrder): each
    // move is a rowsMoved, and each was a store update and a rebuild of
    // every view.
    if (m_favorites.enabled() && !m_mirroringOrder) {
        m_favoritesStore.setMembers(m_favorites.favoriteIds());
    }
}

void AppGridCore::mirrorOrder()
{
    QStringList order;
    for (const FavoriteKey &key : m_favoritesStore.order()) {
        order.append(key.stored());
    }
    m_mirroringOrder = true;
    m_favorites.setOrder(order);
    m_mirroringOrder = false;
    syncMembers(); // once, for all the moves
}

void AppGridCore::setActivityScopingEnabled(bool enabled)
{
    m_activityScope.setEnabled(enabled);
    m_usage.setActivityScoped(enabled);
}
