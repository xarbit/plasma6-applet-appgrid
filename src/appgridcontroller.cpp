/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "appgridcontroller.h"
#include "appgridconfig.h"
#include "documentinfo.h"

#include "appmodelassembly.h"
#include "iconname.h"
#include "menuscanner.h"
#include "menutreesource.h"

#include <KIconLoader>
#include <KSycoca>
#include <QWindow>

#ifdef APPGRID_UNIVERSAL_BUILD
#include "updatechecker.h"
#endif

AppGridController::AppGridController(QObject *parent)
    : QObject(parent)
    , m_core(AppGridCore::shared())
{
    m_menuTreeModel.setStore(&m_menuStore);
    // The category the launcher opens on follows its group moved in AppGrid
    // (docs/menu-editing.md; review 2026-12-20, K5).
    connect(&m_menuTreeModel, &MenuTreeModel::groupMoved, this, [this](const QString &from, const QString &to) {
        if (!m_config) {
            return;
        }
        const QString start = m_config->startCategory();
        const QString followed = MenuScanner::categoryAfterMove(start, from, to);
        if (followed != start) {
            m_config->setStartCategory(followed);
            m_config->save();
        }
    });
    m_filterModel.setSourceModel(m_core->appModel());
    // The runner first: both queue their work on an app-model change, and in
    // this order the runner's refilter (its de-duplication against the apps)
    // runs before the search model's sync, so a keystroke resets the list
    // once, with the final rows. The other way round it resets twice, first
    // with the old de-duplication (review 2026-12-15, B7-SO).
    m_runner.setAppModel(&m_filterModel);
    m_searchModel.setAppModel(&m_filterModel);
    m_searchModel.setRunnerModel(m_runner.filterModel());
    // How much each app was used lately (KActivities, #242): the Most Used
    // sort, and the search's tie-break when that is on. None while no view
    // holds the history (usageHistory()).
    connect(m_core->usage(), &AppUsage::scoresChanged, this, &AppGridController::syncScores);
    syncScores();
    // No settings, no history: nothing reported (setConfig).
    m_launchService.setReportsUse(false);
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

AppGridController::~AppGridController()
{
    // The handles go first, while every model is alive, and nothing of
    // the shared core reaches this view as they go: the last view letting
    // go of the history empties the scores, whose signal reached
    // syncScores() mid-destruction (review 2026-12-20, S2). Let go, not
    // switched off: the badge forgets nothing.
    disconnect(m_core->usage(), nullptr, this, nullptr);
    dropNewApps();
    m_usageHistory.reset();
    m_favorites.reset();
}

void AppGridController::wireLaunchState()
{
    // The store is the one owner of the hidden apps (appgridrc, shared by
    // every variant + the daemon, re-read when another process changes it).
    // The model reads and changes them there.
    LaunchStateStore *state = m_core->launchState();
    m_filterModel.setLaunchState(state);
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
    connect(&m_menuStore, &MenuStore::rebuilt, apps, &AppModel::reloadIfStale);
    if (apps->rowCount() > 0) {
        syncMenu();
    }
    // Hidden apps leave the menu tree too, not only the flat views (QA11).
    const auto syncHidden = [this, state]() {
        m_menuTreeModel.setHiddenApps(state->hiddenApps());
    };
    syncHidden();
    connect(state, &LaunchStateStore::hiddenAppsChanged, this, syncHidden);
}

void AppGridController::setFavoritesEnabled(bool enabled)
{
    if (enabled == (m_favorites != nullptr)) {
        return;
    }
    // Let go after QML has (favoritesChanged): its views drop the models
    // before they are gone.
    std::unique_ptr<ControllerFavorites> gone;
    if (enabled) {
        // The favourites as KActivities lists them rank search results and
        // make the favourites tab's search.
        m_favorites = std::make_unique<ControllerFavorites>(m_core->favorites(), [this]() {
            syncFavorites();
        });
    } else {
        gone = std::move(m_favorites);
    }
    syncFavorites();
    Q_EMIT favoritesChanged();
}

void AppGridController::setUsageHistoryEnabled(bool enabled)
{
    if (enabled == (m_usageHistory != nullptr)) {
        return;
    }
    // Let go after QML has (appUsageChanged), as the favourites.
    std::shared_ptr<AppUsage> gone;
    if (enabled) {
        m_usageHistory = m_core->usageHistory();
    } else {
        gone = std::move(m_usageHistory);
    }
    // Another view may hold the history: its scores are not this view's.
    syncScores();
    Q_EMIT appUsageChanged();
}

void AppGridController::setNewAppBadgeEnabled(bool enabled)
{
    if (enabled == (m_newApps != nullptr)) {
        return;
    }
    if (enabled) {
        m_newApps = m_core->newApps();
        connect(m_newApps.get(), &NewAppsTracker::newAppsChanged, this, [this]() {
            m_filterModel.setNewApps(m_newApps->newApps());
        });
        // Opened from here: no longer new, KActivities told or not (review
        // 2026-12-20, S1).
        connect(&m_launchService, &LaunchService::appLaunched, m_newApps.get(), &NewAppsTracker::markOpened);
        m_filterModel.setNewApps(m_newApps->newApps());
        return;
    }
    // The last view with the badge switched it off: what it saw is
    // forgotten, so on again it starts fresh (owner, 2026-12-20). Not on
    // teardown: quitting is no switch.
    if (m_newApps.use_count() == 1) {
        m_newApps->forget();
    }
    dropNewApps();
}

void AppGridController::dropNewApps()
{
    if (!m_newApps) {
        return;
    }
    disconnect(m_newApps.get(), nullptr, this, nullptr);
    m_newApps.reset();
    m_filterModel.setNewApps({});
}

void AppGridController::syncScores()
{
    m_filterModel.setFrecencyScores(m_usageHistory ? m_usageHistory->scores() : QHash<QString, int>());
}

void AppGridController::syncFavorites()
{
    // None without them: no favourite ranks higher, and no favourite file,
    // link or app outside the menu is in the search (AppFilterModel,
    // AppModel).
    m_filterModel.setFavoriteApps(m_favorites ? m_favorites->model()->favoriteIds() : QStringList());
}

LaunchStateStore *AppGridController::launchState()
{
    return m_core->launchState();
}

void AppGridController::refreshApps()
{
    // KSycoca's own check first: a database rebuilt on disk is opened by
    // the next read, which the stamp below then compares with.
    KSycoca::self()->ensureCacheValid();
    m_core->appModel()->reloadIfStale();
}

AppUsage *AppGridController::appUsage()
{
    return m_usageHistory.get();
}

AppFilterModel *AppGridController::appsModel()
{
    return &m_filterModel;
}

AppGridFavoritesModel *AppGridController::favoritesModel()
{
    return m_favorites ? m_favorites->model() : nullptr;
}

FavoritesGroupedModel *AppGridController::favoritesGroupedModel()
{
    return m_favorites ? m_favorites->grouped() : nullptr;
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
        // No settings, no features (the header's promise) - let go, not
        // switched off: the badge's baseline is kept (review 2026-12-20,
        // S8).
        setFavoritesEnabled(false);
        setUsageHistoryEnabled(false);
        dropNewApps();
        m_launchService.setReportsUse(false);
        m_runner.setEnabled(false);
        m_systemActions.setDiscoverEnabled(false);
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
        // It scopes the favourites' groups and the recents: nothing to scope
        // with neither (review 2026-12-20, S3).
        setActivityScopingEnabled(m_config->enableActivities() && (m_config->enableFavorites() || m_config->enableUsageHistory()));
        // A web link's icon is a favourite's: none fetched without them.
        DocumentInfo::instance()->setWebIconsEnabled(m_config->loadWebIcons() && m_config->enableFavorites());
        // General - Features: what the launcher has at all, given to what
        // owns each - read here and nowhere else.
        m_runner.setEnabled(m_config->useExtraRunners());
        setFavoritesEnabled(m_config->enableFavorites());
        setUsageHistoryEnabled(m_config->enableUsageHistory());
        setNewAppBadgeEnabled(m_config->showNewAppBadge());
        // Nor is AppGrid's own use told to KActivities without it.
        m_launchService.setReportsUse(m_config->enableUsageHistory());
        m_systemActions.setDiscoverEnabled(m_config->enableDiscover());
    };
    apply();
    connect(config, &AppGridConfig::checkForUpdatesChanged, this, apply);
    connect(config, &AppGridConfig::searchUsesFrecencyChanged, this, apply);
    connect(config, &AppGridConfig::searchShowsHiddenChanged, this, apply);
    connect(config, &AppGridConfig::searchDescribesByGenericNameChanged, this, apply);
    connect(config, &AppGridConfig::enableActivitiesChanged, this, apply);
    connect(config, &AppGridConfig::loadWebIconsChanged, this, apply);
    connect(config, &AppGridConfig::useExtraRunnersChanged, this, apply);
    connect(config, &AppGridConfig::enableDiscoverChanged, this, apply);
    connect(config, &AppGridConfig::enableFavoritesChanged, this, apply);
    connect(config, &AppGridConfig::enableUsageHistoryChanged, this, apply);
    connect(config, &AppGridConfig::showNewAppBadgeChanged, this, apply);
}

void AppGridController::setSearchUsesFrecency(bool enabled)
{
    m_filterModel.setSearchUsesFrecency(enabled);
}

void AppGridController::setSearchShowsHidden(bool enabled)
{
    m_filterModel.setSearchShowsHidden(enabled);
}

void AppGridController::setSearchDescribesByGenericName(bool enabled)
{
    m_searchModel.setDescribeByGenericName(enabled);
}

QStringList AppGridController::themeIconNames(int context) const
{
    const bool known = context >= KIconLoader::Any && context <= KIconLoader::StatusIcon;
    const auto kind = known ? static_cast<KIconLoader::Context>(context) : KIconLoader::Any;
    return IconName::fromPaths(KIconLoader::global()->queryIcons(KIconLoader::Desktop, kind));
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
