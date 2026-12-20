/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include "apps/appmodel.h"
#include "apps/defaultappsprovider.h"
#include "favorites/activityscope.h"
#include "favorites/favoritesfeature.h"
#include "state/launchstatestore.h"
#include "usage/appusage.h"
#include "usage/newappstracker.h"

#include <QObject>

#include <memory>

/**
 * @brief What a launcher process knows, once: the apps, the launch state,
 * the favourites (#243).
 *
 * Every launcher view in a process - the daemon's window, each Panel
 * widget in plasmashell - is an AppGridController over this one core: one
 * menu scan, one LaunchStateStore, one FavoritesFeature (while a view has
 * the favourites on). Two widgets in one plasmashell had a copy each, kept in
 * step only through the files. What a view has of its own - the search,
 * the open folder, a drag - stays in its controller.
 *
 * Between processes the truth is outside them: KActivities (which
 * favourites, shared with Kickoff) and appgridrc (their arrangement, the
 * launch state); each process's core reads them and makes every edit on
 * what is stored (FavoritesStore::setFreshen).
 */
class AppGridCore : public QObject
{
    Q_OBJECT

public:
    /** The process's core: the one alive, or a new one. It lives while a
     *  controller holds it - the last widget removed, it goes. */
    static std::shared_ptr<AppGridCore> shared();
    ~AppGridCore() override;

    [[nodiscard]] AppModel *appModel()
    {
        return &m_appModel;
    }
    [[nodiscard]] LaunchStateStore *launchState()
    {
        return &m_launchState;
    }
    /** The favourites, for a launcher that has them switched on: the ones
     *  there, or made now. They go with the last holder - with none, no
     *  KActivities client and no store run (General - Features). */
    [[nodiscard]] std::shared_ptr<FavoritesFeature> favorites();
    [[nodiscard]] DefaultAppsProvider *defaultApps()
    {
        return &m_defaultApps;
    }
    /** The usage history - recents and scores, from KActivities (#242) -
     *  for a launcher that has it switched on: there while any launcher
     *  holds it, gone with the last (General - Enable/Disable Core
     *  Features). */
    [[nodiscard]] std::shared_ptr<AppUsageProvider> usageHistory();
    /** The new-app badge's tracker, for a launcher that has the badge
     *  switched on: it, and the query of which apps were used, run while
     *  any launcher holds this (General - Enable/Disable Core Features). */
    [[nodiscard]] std::shared_ptr<NewAppsTracker> newApps();
    /** Per-activity favourites folders, recents and scores on or off (the
     *  launcher setting). */
    void setActivityScopingEnabled(bool enabled);

private:
    AppGridCore();

    AppModel m_appModel;
    // Resolves the default apps off the constructor and on change only.
    DefaultAppsProvider m_defaultApps;
    LaunchStateStore m_launchState;
    // While a launcher holds them (favorites()).
    std::weak_ptr<FavoritesFeature> m_favorites;
    // The activity the store scopes the folders to (none unless per-activity
    // favourites are on); the store itself stays KConfig-only.
    ActivityScope m_activityScope;
    // The features, each there while a launcher holds it.
    std::weak_ptr<AppUsageProvider> m_usageHistory;
    std::weak_ptr<NewAppsTracker> m_newApps;
    // Per-activity recents and scores: for the history when it is made.
    bool m_activityScoped = false;
};
