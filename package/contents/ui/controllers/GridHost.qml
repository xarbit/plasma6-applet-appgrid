/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    What the launcher's grids (the app grid, the category sections and the
    menu folders) share with the panel that hosts them: the models and objects
    they read, and the requests they make of it. The panel builds one and
    handles each request once; a grid takes the host instead of having each
    of these passed and each of its requests forwarded by hand.
*/

pragma ComponentBehavior: Bound

import QtQuick
import dev.xarbit.appgrid.models

QtObject {
    id: host
    // --- What the grids read ---

    // AppFilterModel: the apps, their categories, recents and badges.
    property var appsModel: null
    // FavoritesManager: favourites and their folders.
    property var favoritesManager: null
    // The controller's LaunchStateStore: the hidden apps.
    property var launchState: null
    // The controller's AppUsage: how the apps were used (KActivities, #242).
    property var appUsage: null
    // The Recently Used row as shown: the recents without uninstalled or
    // hidden apps. One instance, so the header's tiles and every grid's
    // keyboard index count the same list.
    readonly property RecentAppsModel recentApps: RecentAppsModel {
        usage: host.appUsage
        launchState: host.launchState
        // A chosen number; 0 (as many as fit) keeps them all, and the row
        // shows what fits (RecentAppsHeader).
        limit: host.recentAppsCount
        favorites: (host.favoritesManager && host.favoritesManager.sharedFavoritesModel) || null
        hideFavorites: host.hideFavoriteRecents
    }
    // The DragSource of the launcher's own drags; null disables dragging.
    property var dragSource: null
    // The search field, where focus returns when the user starts typing.
    property Item searchField: null
    // It stands below the grid: Down from the last row goes back to it.
    property bool fieldBelow: false
    // How the cells draw (CellStyle).
    property var cellStyle: null
    // Columns of a grid that doesn't fit its own.
    property int columns: 5
    // How many recents the row shows; 0: as many as fit (#216).
    property int recentAppsCount: 0
    // Leave the favourites out of the row (#233).
    property bool hideFavoriteRecents: false

    // --- What the grids ask for ---

    // Launch the app at @p index of appsModel.
    signal launchAppRequested(int index)
    // Launch @p storageId: an app, a jump-list action, a favourite.
    signal launchRequested(string storageId)
    // Launch several apps at once (Enter on a multi-selection).
    signal bulkLaunchRequested(var sids)
    // Alt+Left / Alt+Right: the previous or next category.
    signal categoryNavRequested(int direction)
    // The app menu for @p storageId, with the grid's selection; opened on the
    // recents row, it can forget the app's use (#242). @p menuScope: the
    // menu path it is shown under where the view knows one (a section's,
    // a sub-section's), else undefined - the menu's edits start there
    // (docs/menu-editing.md).
    signal appMenuRequested(string storageId, string desktopFile, var selectedSids, bool fromRecents, var menuScope)
    // A menu opened from the keyboard (the menu key) opens at @p item's
    // (@p x, @p y), the current cell's: the views say so just before they
    // ask for it. A press puts it where the pointer is (review 2026-12-22,
    // F2D9: it opened at the last press).
    signal menuAnchorRequested(Item item, real x, real y)
}
