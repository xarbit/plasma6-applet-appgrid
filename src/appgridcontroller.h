/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include <QObject>
#include <QPointer>
#include <QRect>

#include "appfiltermodel.h"
#include "appgridcore.h"
#include "appgridfavoritesmodel.h"
#include "categoryrowsmodel.h"
#include "controllerfavorites.h"
#include "launchservice.h"
#include "launchstatestore.h"
#include "menustore.h"
#include "menutreemodel.h"
#include "plasmoidclient.h"
#include "runnerservice.h"
#include "systemactions.h"
#include "unifiedsearchmodel.h"

#ifdef APPGRID_UNIVERSAL_BUILD
#include "updatechecker.h"
#endif

class QWindow;

/**
 * @brief One launcher view: the daemon's window, or one Panel widget.
 *
 * What the process knows - the apps, the launch state, the favourites -
 * is the AppGridCore every controller in it shares (#243); a controller
 * holds what a view has of its own: the search and category filter, the
 * favourites' open folder and drag, the category rows, the menu tree's
 * open path, and the search. Launching (launchService),
 * KRunner search (runner), the calls to the center plasmoid (plasmoidClient)
 * and the actions on the rest of the system (systemActions) are services it
 * owns and exposes. It carries no Plasma::Applet dependency,
 * so it is driven both by the AppGridPlugin applet and by the standalone
 * `appgrid` executable.
 *
 * The few pieces that genuinely need the applet - the activation-inversion,
 * the in-process pin - stay in AppGridPlugin.
 */
class AppGridConfig;

class AppGridController : public QObject
{
    Q_OBJECT
    Q_PROPERTY(AppFilterModel *appsModel READ appsModel CONSTANT)
    // Null while the favourites are switched off (General - Features).
    Q_PROPERTY(AppGridFavoritesModel *favoritesModel READ favoritesModel NOTIFY favoritesChanged)
    Q_PROPERTY(FavoritesGroupedModel *favoritesGroupedModel READ favoritesGroupedModel NOTIFY favoritesChanged)
    Q_PROPERTY(MenuTreeModel *menuTreeModel READ menuTreeModel CONSTANT)
    Q_PROPERTY(CategoryRowsModel *categoryRowsModel READ categoryRowsModel CONSTANT)
    Q_PROPERTY(QAbstractItemModel *runnerModel READ runnerModel CONSTANT)
    Q_PROPERTY(UnifiedSearchModel *searchModel READ searchModel CONSTANT)
    Q_PROPERTY(RunnerService *runner READ runner CONSTANT)
    Q_PROPERTY(PlasmoidClient *plasmoidClient READ plasmoidClient CONSTANT)
    Q_PROPERTY(SystemActions *systemActions READ systemActions CONSTANT)
    Q_PROPERTY(LaunchService *launchService READ launchService CONSTANT)
    // The hidden apps (and the favourites folders).
    Q_PROPERTY(LaunchStateStore *launchState READ launchState CONSTANT)
    // How the apps were used (KActivities): the recents row, Forget (#242).
    // Null while the usage history is switched off (General - Features).
    Q_PROPERTY(AppUsage *appUsage READ appUsage NOTIFY appUsageChanged)
    // Drives QML's "Check for updates" visibility + i: view "Install" row.
    Q_PROPERTY(bool isUniversalBuild READ isUniversalBuild CONSTANT)
#ifdef APPGRID_UNIVERSAL_BUILD
    Q_PROPERTY(UpdateChecker *updateChecker READ updateChecker CONSTANT)
#endif

public:
    explicit AppGridController(QObject *parent = nullptr);
    ~AppGridController() override;

    [[nodiscard]] AppFilterModel *appsModel();
    /** The KActivities favourites, shared with Kicker/Kickoff; null while
     *  the settings have them off, or before there are settings. */
    [[nodiscard]] AppGridFavoritesModel *favoritesModel();
    /** This view's favourites tab, with its folders (issue #18); null as
     *  favoritesModel(). */
    [[nodiscard]] FavoritesGroupedModel *favoritesGroupedModel();
    /** The read-only kmenuedit folder tree of the category folders (issue #201). */
    [[nodiscard]] MenuTreeModel *menuTreeModel();
    /** The category sections' header, sub-header and app rows. */
    [[nodiscard]] CategoryRowsModel *categoryRowsModel();
    /** The shared launch-state store (appgridrc); the plasmoid uses it to seed
     *  the store from its old per-applet config on upgrade. */
    [[nodiscard]] LaunchStateStore *launchState();
    [[nodiscard]] AppUsage *appUsage();
    [[nodiscard]] QAbstractItemModel *runnerModel();
    [[nodiscard]] UnifiedSearchModel *searchModel();
    [[nodiscard]] RunnerService *runner();
    [[nodiscard]] PlasmoidClient *plasmoidClient();
    [[nodiscard]] SystemActions *systemActions();
    [[nodiscard]] LaunchService *launchService();
    [[nodiscard]] bool isUniversalBuild() const;
#ifdef APPGRID_UNIVERSAL_BUILD
    [[nodiscard]] UpdateChecker *updateChecker();
#endif

    /** The launcher settings this controller follows: the update check,
     *  the search toggles and activity scoping, applied now and on every
     *  change. Its owner sets it once it has the settings; nothing in QML
     *  has to touch the controller for it (review 2026-12-14, D2-DS: the
     *  Panel widget's QML did, and built the controller at login). */
    void setConfig(AppGridConfig *config);

    /** The categories the launcher shows, in the menu's order, each as
     *  {name, icon, key} - for the settings' start tab (#222). */
    [[nodiscard]] Q_INVOKABLE QVariantList categoryList() const;
    /** The icon theme's icon names of @p context (a KIconLoader::Context;
     *  Any for one it does not know), for choosing a group's icon inside the
     *  launcher: KDE's own chooser is a window of its own, which shows
     *  behind the launcher's overlay. */
    [[nodiscard]] Q_INVOKABLE QStringList themeIconNames(int context) const;
    /** The launcher opened: the apps read again if KDE's menu database
     *  changed since they were - an app removed or added while it was
     *  closed. KSycoca's databaseChanged, which they follow, can be lost
     *  (docs/menu-editing.md); this does not wait for it. */
    Q_INVOKABLE void refreshApps();

Q_SIGNALS:
    /** The favourites came or went (General - Features). */
    void favoritesChanged();
    /** The usage history came or went (General - Features). */
    void appUsageChanged();

private:
    // Applied from the settings (setConfig) - not set from outside, which
    // would go out of step with them (review 2026-12-15, D11-SO).
    /** Enable/disable the search-time frecency bias (on by default; the
     *  user's choice in ConfigSearch). */
    void setSearchUsesFrecency(bool enabled);
    /** Surface hidden apps in search results when @p enabled is true. */
    void setSearchShowsHidden(bool enabled);
    /** Describe app results by their GenericName instead of their Comment
     *  when @p enabled is true (#210). */
    void setSearchDescribesByGenericName(bool enabled);
    /** Opt-in per-activity scoping (favorites menus + folders). Off (default)
     *  feeds the store an empty activity so folders stay global. */
    void setActivityScopingEnabled(bool enabled);

    // Push the store's lists into the model on load + external change, and the
    // model's own mutations (hide, launch, recents) back into the store. The
    // equality guards on both sides stop the round-trip from looping.
    void wireLaunchState();

    // The process's core, shared with every other view in it. Declared
    // first: it outlives this view's models over it.
    std::shared_ptr<AppGridCore> m_core;
    // This view's favourites, while it has them on. Before the core goes.
    std::unique_ptr<ControllerFavorites> m_favorites;
    // From the settings only, as the favourites.
    void setUsageHistoryEnabled(bool enabled);
    // The scores into the filter model: none without the history.
    void syncScores();
    // From the settings only, as the history.
    void setNewAppBadgeEnabled(bool enabled);
    // Let go of the badge's tracker, not switched off: nothing forgotten.
    void dropNewApps();
    // From the settings only: on, made (or the process's taken); off, let go.
    void setFavoritesEnabled(bool enabled);
    // Their ids into the search's ranking: none without them.
    void syncFavorites();
    AppFilterModel m_filterModel;
    CategoryRowsModel m_categoryRows;
    // Writes the menu edits (docs/menu-editing.md); before the model that
    // holds it.
    MenuStore m_menuStore;
    MenuTreeModel m_menuTreeModel;
    RunnerService m_runner;
    UnifiedSearchModel m_searchModel;
    PlasmoidClient m_plasmoidClient;
    SystemActions m_systemActions;
    LaunchService m_launchService;
#ifdef APPGRID_UNIVERSAL_BUILD
    UpdateChecker *m_updateChecker = nullptr;
#endif
    QPointer<AppGridConfig> m_config;
    // The usage history - recents, scores - while this view has it on.
    // Let go first, in the destructor.
    std::shared_ptr<AppUsageProvider> m_usageHistory;
    // The new-app badge's tracker while this view shows the badge.
    std::shared_ptr<NewAppsTracker> m_newApps;
};
