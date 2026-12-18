/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "appgridcontroller.h"
#include "appgridconfig.h"
#include "documentinfo.h"

#include "appmodelassembly.h"
#include "menuscanner.h"
#include "menutreesource.h"

#include <KRunner/ResultsModel>
#include <KSycoca>
#include <QWindow>

#ifdef APPGRID_UNIVERSAL_BUILD
#include "updatechecker.h"
#endif

AppGridController::AppGridController(QObject *parent)
    : QObject(parent)
    , m_core(AppGridCore::shared())
{
    m_filterModel.setSourceModel(m_core->appModel());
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
    FrecencyProvider *frecency = m_core->frecency();
    connect(frecency, &FrecencyProvider::scoresChanged, this, [this, frecency]() {
        m_filterModel.setFrecencyScores(frecency->scores());
    });
    // The default apps rank search results; the provider resolves them shortly
    // after startup and again whenever they change.
    DefaultAppsProvider *defaults = m_core->defaultApps();
    const auto syncDefaults = [this, defaults]() {
        const QSet<QString> apps = defaults->defaults();
        m_filterModel.setDefaultApps(QStringList(apps.cbegin(), apps.cend()));
        m_filterModel.setPreferredApps(defaults->preferred());
    };
    connect(defaults, &DefaultAppsProvider::changed, this, syncDefaults);
    syncDefaults();
    wireLaunchState();
}

void AppGridController::wireLaunchState()
{
    // The store is the one owner of the hidden apps, recents and launch counts
    // (appgridrc, shared by every variant + the daemon, re-read when another
    // process changes it). The model reads and changes them there.
    LaunchStateStore *state = m_core->launchState();
    m_filterModel.setLaunchState(state);
    NewAppsTracker *tracker = m_core->newApps();
    m_filterModel.setNewApps(tracker->newApps());
    connect(tracker, &NewAppsTracker::newAppsChanged, &m_filterModel, [this, tracker]() {
        m_filterModel.setNewApps(tracker->newApps());
    });
    // The category sections group the filtered apps themselves, while they
    // are shown, after the menu: its categories and folders; the kmenuedit
    // folder tree (#201) from the same cached menu scan: no second
    // KServiceGroup walk, a few hundred small nodes. A view made after the
    // scan reads it now.
    AppModel *apps = m_core->appModel();
    m_categoryRows.setSourceModel(&m_filterModel);
    const auto syncMenu = [this, apps]() {
        m_categoryRows.setMenu(apps->categories(), apps->menuFolders());
        m_menuTreeModel.setTree(MenuTreeSource::fromScan(apps->menuFolders(), apps->occurrences()));
    };
    connect(apps, &QAbstractItemModel::modelReset, this, syncMenu);
    if (apps->rowCount() > 0) {
        syncMenu();
    }
    // Hidden apps leave the menu tree too, not only the flat views (QA11).
    const auto syncHidden = [this, state]() {
        m_menuTreeModel.setHiddenApps(state->hiddenApps());
    };
    syncHidden();
    connect(state, &LaunchStateStore::hiddenAppsChanged, this, syncHidden);
    m_favoritesGrouped.setStore(m_core->favoritesStore());
    // The favourites as KActivities lists them rank search results and
    // make the favourites tab's search.
    AppGridFavoritesModel *favorites = m_core->favorites();
    const auto syncFavorites = [this, favorites]() {
        m_filterModel.setFavoriteApps(favorites->favoriteIds());
    };
    syncFavorites();
    connect(favorites, &AppGridFavoritesModel::enabledChanged, this, syncFavorites);
    connect(favorites, &QAbstractItemModel::rowsInserted, this, syncFavorites);
    connect(favorites, &QAbstractItemModel::rowsRemoved, this, syncFavorites);
    connect(favorites, &QAbstractItemModel::rowsMoved, this, syncFavorites);
    connect(favorites, &QAbstractItemModel::modelReset, this, syncFavorites);
    connect(favorites, &QAbstractItemModel::layoutChanged, this, syncFavorites);
}

LaunchStateStore *AppGridController::launchState()
{
    return m_core->launchState();
}

AppFilterModel *AppGridController::appsModel()
{
    return &m_filterModel;
}

AppGridFavoritesModel *AppGridController::favoritesModel()
{
    return m_core->favorites();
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
        DocumentInfo::instance()->setWebIconsEnabled(m_config->loadWebIcons());
        m_runner.setExtraRunners(m_config->useExtraRunners());
    };
    apply();
    connect(config, &AppGridConfig::checkForUpdatesChanged, this, apply);
    connect(config, &AppGridConfig::searchUsesFrecencyChanged, this, apply);
    connect(config, &AppGridConfig::searchShowsHiddenChanged, this, apply);
    connect(config, &AppGridConfig::searchDescribesByGenericNameChanged, this, apply);
    connect(config, &AppGridConfig::enableActivitiesChanged, this, apply);
    connect(config, &AppGridConfig::loadWebIconsChanged, this, apply);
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
    m_core->frecency()->setEnabled(enabled);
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
    const AppModel *apps = m_core->appModel();
    for (const QString &key : apps->categories()) {
        out.append(
            QVariantMap{{QStringLiteral("name"), apps->categoryName(key)}, {QStringLiteral("icon"), apps->categoryIcon(key)}, {QStringLiteral("key"), key}});
    }
    return out;
}

void AppGridController::setActivityScopingEnabled(bool enabled)
{
    m_core->setActivityScopingEnabled(enabled);
}
