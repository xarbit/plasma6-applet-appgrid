/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include "activityscope.h"
#include "appmodel.h"
#include "appusage.h"
#include "defaultappsprovider.h"
#include "favoritesfeature.h"
#include "launchstatestore.h"
#include "newappstracker.h"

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
    /** How the apps were used, from KActivities (#242): which ever were
     *  (the new-app badge). The history - recents and scores - only while
     *  held (usageHistory()). */
    [[nodiscard]] AppUsage *usage()
    {
        return &m_usage;
    }
    /** The usage history, for a launcher that has it switched on: its
     *  recents and scores are read from KActivities while any launcher
     *  holds this, and not once the last lets go (General - Features). */
    [[nodiscard]] std::shared_ptr<AppUsage> usageHistory();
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
    AppUsageProvider m_usage;
    // While a launcher holds the history (usageHistory()).
    std::weak_ptr<AppUsage> m_usageHistory;
    // While a launcher holds it (newApps()); it reads m_usage.
    std::weak_ptr<NewAppsTracker> m_newApps;
};
