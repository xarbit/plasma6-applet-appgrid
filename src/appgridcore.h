/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include "activityscope.h"
#include "appgridfavoritesmodel.h"
#include "appmodel.h"
#include "defaultappsprovider.h"
#include "favoritesstore.h"
#include "frecencyprovider.h"
#include "launchstatestore.h"
#include "newappstracker.h"
#include "usedappsprovider.h"

#include <QObject>
#include <QTimer>

#include <memory>

/**
 * @brief What a launcher process knows, once: the apps, the launch state,
 * the favourites (#243).
 *
 * Every launcher view in a process - the daemon's window, each Panel
 * widget in plasmashell - is an AppGridController over this one core: one
 * menu scan, one LaunchStateStore, one KActivities client, one
 * FavoritesStore. Two widgets in one plasmashell had a copy each, kept in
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
    /** The KActivities favourites, shared with Kicker/Kickoff. */
    [[nodiscard]] AppGridFavoritesModel *favorites()
    {
        return &m_favorites;
    }
    /** The favourites' one source of truth in the process. */
    [[nodiscard]] FavoritesStore *favoritesStore()
    {
        return &m_favoritesStore;
    }
    [[nodiscard]] DefaultAppsProvider *defaultApps()
    {
        return &m_defaultApps;
    }
    [[nodiscard]] FrecencyProvider *frecency()
    {
        return &m_frecencyProvider;
    }
    [[nodiscard]] NewAppsTracker *newApps()
    {
        return &m_newAppsTracker;
    }
    /** Per-activity favourites folders on or off (the launcher setting). */
    void setActivityScopingEnabled(bool enabled);

private:
    AppGridCore();
    // KActivities' list into the store (not while mirrorOrder() moves rows).
    void syncMembers();
    // The arrangement into AppGrid's own KActivities order.
    void mirrorOrder();

    AppModel m_appModel;
    // Resolves the default apps off the constructor and on change only.
    DefaultAppsProvider m_defaultApps;
    LaunchStateStore m_launchState;
    AppGridFavoritesModel m_favorites;
    // KActivities, through m_favorites, says which there are; m_launchState
    // how they are arranged.
    FavoritesStore m_favoritesStore{&m_favorites};
    // The activity the store scopes the folders to (none unless per-activity
    // favourites are on); the store itself stays KConfig-only.
    ActivityScope m_activityScope;
    FrecencyProvider m_frecencyProvider;
    UsedAppsProvider m_usedApps;
    // Declared after m_usedApps: the tracker subscribes to it on construction.
    NewAppsTracker m_newAppsTracker;
    QTimer m_orderMirror;
    bool m_mirroringOrder = false;
};
