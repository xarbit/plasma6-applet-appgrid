/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "appgridcontroller.h"
#include "appgridconfig.h"
#include "appgridfiles.h"
#include "configsync.h"

#include "appgridconstants.h"
#include "appmodelassembly.h"
#include "configcleanup.h"
#include "menuscanner.h"
#include "menutreesource.h"

#include <KConfigGroup>
#include <KRunner/ResultsModel>
#include <KSycoca>
#include <QWindow>

#ifdef APPGRID_UNIVERSAL_BUILD
#include "updatechecker.h"
#endif

AppGridController::AppGridController(QObject *parent)
    : QObject(parent)
    , m_newAppsTracker(&m_usedApps)
{
    m_filterModel.setSourceModel(&m_appModel);
    // Every app launch, wherever it came from, counts towards recents and the
    // launch counts.
    connect(&m_launchService, &LaunchService::appLaunched, &m_filterModel, &AppFilterModel::recordRecentLaunch);
    // The runner first: both queue their work on an app-model change, and in
    // this order the runner's refilter (its de-duplication against the apps)
    // runs before the search model's sync, so a keystroke resets the list
    // once, with the final rows. The other way round it resets twice, first
    // with the old de-duplication (review 2026-12-15, B7-SO).
    m_runner.setAppModel(&m_filterModel);
    m_searchModel.setAppModel(&m_filterModel);
    m_searchModel.setRunnerModel(m_runner.filterModel());

    // The FrecencyProvider stays dormant until the settings turn the search
    // bias on (setConfig). When active, every refresh of the KAStats ranking forwards
    // directly into the filter model's tiebreak input.
    connect(&m_frecencyProvider, &FrecencyProvider::scoresChanged, this, [this]() {
        m_filterModel.setFrecencyScores(m_frecencyProvider.scores());
    });
    // The default apps rank search results; the provider resolves them shortly
    // after startup and again whenever they change.
    connect(&m_defaultApps, &DefaultAppsProvider::changed, this, [this]() {
        const QSet<QString> defaults = m_defaultApps.defaults();
        m_filterModel.setDefaultApps(QStringList(defaults.cbegin(), defaults.cend()));
        m_filterModel.setPreferredApps(m_defaultApps.preferred());
    });
    wireLaunchState();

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

void AppGridController::wireLaunchState()
{
    // The store is the one owner of the hidden apps, recents and launch counts
    // (appgridrc, shared by every variant + the daemon, re-read when another
    // process changes it). The model reads and changes them there.
    m_filterModel.setLaunchState(&m_launchState);

    // New-app badge: NewAppsTracker diffs the installed set against its persisted
    // baseline (Kickoff's model) and pushes the badge set to the filter. Re-run
    // the diff whenever the app list changes (KSycoca → AppModel reset); the
    // tracker also recomputes on its own when KActivities usage changes.
    const auto onAppListChanged = [this]() {
        const QStringList installed = m_appModel.storageIds();
        m_newAppsTracker.refresh(installed);
    };
    onAppListChanged();
    connect(&m_appModel, &QAbstractItemModel::modelReset, this, onAppListChanged);

    m_filterModel.setNewApps(m_newAppsTracker.newApps());
    connect(&m_newAppsTracker, &NewAppsTracker::newAppsChanged, &m_filterModel, [this]() {
        m_filterModel.setNewApps(m_newAppsTracker.newApps());
    });

    // Per-activity folders: the store scopes them to the activity ActivityScope
    // reports (none while per-activity favourites are off) and drops the layouts
    // of activities removed in Plasma. It re-reads that activity's layout and
    // emits the folders/layout-changed signals the grouped-model wiring below
    // handles.
    connect(&m_activityScope, &ActivityScope::activityChanged, &m_launchState, [this](const QString &activity) {
        m_launchState.setScope(activity, m_activityScope.isSettled());
    });
    connect(&m_activityScope, &ActivityScope::activitiesChanged, &m_launchState, &LaunchStateStore::pruneActivities);

    // The category sections group the filtered apps themselves, while they
    // are shown, after the menu: its categories and folders.
    m_categoryRows.setSourceModel(&m_filterModel);
    connect(&m_appModel, &QAbstractItemModel::modelReset, &m_categoryRows, [this]() {
        m_categoryRows.setMenu(m_appModel.categories(), m_appModel.menuFolders());
    });
    // The kmenuedit folder tree (#201), from the same cached menu scan: no
    // second KServiceGroup walk, a few hundred small nodes.
    connect(&m_appModel, &QAbstractItemModel::modelReset, &m_menuTreeModel, [this]() {
        m_menuTreeModel.setTree(MenuTreeSource::fromScan(m_appModel.menuFolders(), m_appModel.occurrences()));
    });

    // The favourites (#18, #243): one FavoritesStore holds what KActivities
    // lists and how appgridrc arranges it, keyed as KActivities spells
    // them; the grouped model is a view of it. Each source -> store is a
    // plain read (a load, another launcher's save, KActivities' list); store
    // -> appgridrc happens only on arrangementEdited, a user edit here. An
    // incoming change is never echoed back.
    m_favoritesStore.setMenuIdResolver(&AppGridFavoritesModel::menuIdOf);
    m_favoritesStore.setStoredArrangement(m_launchState.favoriteArrangement());
    m_favoritesGrouped.setStore(&m_favoritesStore);
    // Every edit made on what is stored now: another launcher process may
    // have saved since (#243); favoriteArrangementChanged brings it in.
    m_favoritesStore.setFreshen([this]() {
        m_launchState.refresh();
    });
    // Hidden apps leave the grouped views too, not only the flat ones (QA11).
    const auto syncHidden = [this]() {
        const QStringList hidden = m_launchState.hiddenApps();
        m_favoritesStore.setHidden(hidden);
        m_menuTreeModel.setHiddenApps(hidden);
    };
    syncHidden();
    connect(&m_launchState, &LaunchStateStore::hiddenAppsChanged, this, syncHidden);
    connect(&m_launchState, &LaunchStateStore::favoriteArrangementChanged, &m_favoritesStore, [this]() {
        m_favoritesStore.setStoredArrangement(m_launchState.favoriteArrangement());
    });
    connect(&m_favoritesStore, &FavoritesStore::arrangementEdited, &m_launchState, [this]() {
        m_launchState.setFavoriteArrangement(m_favoritesStore.arrangement());
        // AppGrid's own KActivities order, as every KActivities client keeps
        // one (Kickoff, Kicker: a new one may start from it): the
        // arrangement, flat, one way (#243).
        QStringList order;
        for (const FavoriteKey &key : m_favoritesStore.order()) {
            order.append(key.stored());
        }
        m_favorites.setOrder(order);
    });

    // The favourites list is held in three places: the KActivities model (the
    // source of truth), the filter model (favourites-only view, search ranking)
    // and the folder layout. Push it on every change, synchronously, so a
    // folder edit right after an unfavourite already sees the shorter list.
    const auto syncFavorites = [this]() {
        const QStringList ids = m_favorites.favoriteIds();
        m_filterModel.setFavoriteApps(ids);
        // Only once KActivities answers: before, an empty list says nothing,
        // and the folder layout shows as stored.
        if (m_favorites.enabled()) {
            m_favoritesStore.setMembers(ids);
        }
    };
    connect(&m_favorites, &AppGridFavoritesModel::enabledChanged, this, syncFavorites);
    // Unfavourited here: out of the arrangement too, whichever path asked.
    connect(&m_favorites, &AppGridFavoritesModel::favoriteRemoved, &m_favoritesStore, [this](const QStringList &storageIds) {
        for (const QString &sid : storageIds) {
            m_favoritesStore.forget(m_favoritesStore.keyOf(sid));
        }
    });
    connect(&m_favorites, &QAbstractItemModel::rowsInserted, this, syncFavorites);
    connect(&m_favorites, &QAbstractItemModel::rowsRemoved, this, syncFavorites);
    connect(&m_favorites, &QAbstractItemModel::rowsMoved, this, syncFavorites);
    connect(&m_favorites, &QAbstractItemModel::modelReset, this, syncFavorites);
    connect(&m_favorites, &QAbstractItemModel::layoutChanged, this, syncFavorites);
    m_favorites.initForClient(QString(AppGrid::FavoritesClientId));
}

LaunchStateStore *AppGridController::launchState()
{
    return &m_launchState;
}

AppFilterModel *AppGridController::appsModel()
{
    return &m_filterModel;
}

AppGridFavoritesModel *AppGridController::favoritesModel()
{
    return &m_favorites;
}

FavoritesGroupedModel *AppGridController::favoritesGroupedModel()
{
    return &m_favoritesGrouped;
}

CategoryRowsModel *AppGridController::categoryRowsModel()
{
    return &m_categoryRows;
}

MenuTreeModel *AppGridController::menuTreeModel()
{
    return &m_menuTreeModel;
}

QAbstractItemModel *AppGridController::runnerModel()
{
    return m_runner.filterModel();
}

QObject *AppGridController::runnerSourceModel()
{
    return m_runner.resultsModel();
}

RunnerService *AppGridController::runner()
{
    return &m_runner;
}

PlasmoidClient *AppGridController::plasmoidClient()
{
    return &m_plasmoidClient;
}

LaunchService *AppGridController::launchService()
{
    return &m_launchService;
}

SystemActions *AppGridController::systemActions()
{
    return &m_systemActions;
}

UnifiedSearchModel *AppGridController::searchModel()
{
    return &m_searchModel;
}

bool AppGridController::isUniversalBuild() const
{
#ifdef APPGRID_UNIVERSAL_BUILD
    return true;
#else
    return false;
#endif
}

#ifdef APPGRID_UNIVERSAL_BUILD
UpdateChecker *AppGridController::updateChecker()
{
    if (!m_updateChecker) {
        const QString version = QString::fromUtf8(APPGRID_VERSION);
        m_updateChecker = new UpdateChecker(version, this);
    }
    return m_updateChecker;
}
#endif

void AppGridController::setConfig(AppGridConfig *config)
{
    if (m_config) {
        disconnect(m_config, nullptr, this, nullptr);
    }
    m_config = config;
    if (!config) {
        return;
    }
    const auto apply = [this]() {
#ifdef APPGRID_UNIVERSAL_BUILD
        // Built only when wanted: an off checker need not exist.
        if (m_config->checkForUpdates() || m_updateChecker) {
            updateChecker()->setEnabled(m_config->checkForUpdates());
        }
#endif
        setSearchUsesFrecency(m_config->searchUsesFrecency());
        setSearchShowsHidden(m_config->searchShowsHidden());
        setSearchDescribesByGenericName(m_config->searchDescribesByGenericName());
        setActivityScopingEnabled(m_config->enableActivities());
        m_runner.setExtraRunners(m_config->useExtraRunners());
    };
    apply();
    connect(config, &AppGridConfig::checkForUpdatesChanged, this, apply);
    connect(config, &AppGridConfig::searchUsesFrecencyChanged, this, apply);
    connect(config, &AppGridConfig::searchShowsHiddenChanged, this, apply);
    connect(config, &AppGridConfig::searchDescribesByGenericNameChanged, this, apply);
    connect(config, &AppGridConfig::enableActivitiesChanged, this, apply);
    connect(config, &AppGridConfig::useExtraRunnersChanged, this, apply);
}

void AppGridController::setSearchUsesFrecency(bool enabled)
{
    // Order matters: flip the filter model's usage flag first, then drive the
    // provider. On enable, the flag is already true when the provider's first
    // scoresChanged arrives → one invalidate. On disable, the flag is already
    // false when the provider's teardown clears its scores → no spurious
    // invalidate from the cleared hash.
    m_filterModel.setSearchUsesFrecency(enabled);
    m_frecencyProvider.setEnabled(enabled);
}

void AppGridController::setSearchShowsHidden(bool enabled)
{
    m_filterModel.setSearchShowsHidden(enabled);
}

void AppGridController::setSearchDescribesByGenericName(bool enabled)
{
    m_searchModel.setDescribeByGenericName(enabled);
}

QVariantList AppGridController::categoryList() const
{
    // "key": what the start-category setting stores - not the translated
    // name (review 2026-12-13, Z1-DS).
    QVariantList out;
    for (const QString &key : m_appModel.categories()) {
        out.append(QVariantMap{{QStringLiteral("name"), m_appModel.categoryName(key)},
                               {QStringLiteral("icon"), m_appModel.categoryIcon(key)},
                               {QStringLiteral("key"), key}});
    }
    return out;
}

void AppGridController::setActivityScopingEnabled(bool enabled)
{
    m_activityScope.setEnabled(enabled);
}
