/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    When the app grid shows the Recently Used row above it. Pure, so the
    rule is tested on its own (tst_RecentsRow).
*/

.pragma library

// @p state:
//   enabled            the "Show recently used" setting
//   searching          a search is typed
//   filtered           a category is picked
//   recentCount        recents there are to show
//   insideFolder       a folder is open in the grid (#18)
//   startWithFavorites the "Start with favorites" setting
//   favoritesActive    the Favorites tab is shown
//
// With startWithFavorites on, the recents belong to the Favorites tab;
// off, to All, whatever its sort: the last used are not the most used.
// Never while searching, filtered, inside a folder - the folder is what
// the grid shows - or with nothing to show.
function shown(state) {
    if (!state.enabled || state.searching || state.filtered || state.insideFolder || state.recentCount === 0)
        return false
    if (state.startWithFavorites)
        return state.favoritesActive
    return !state.favoritesActive
}

// Whether the row can show anywhere with these settings - the settings
// page offers "Show recently used" only then. @p settings:
//   folders            the apps show in the menu's folders
//   startWithFavorites the "Start with favorites" setting
// The one grid and the category titles always have the row; the menu
// folders none, so only the favourites can (review 2026-12-15, F11-SO).
function possible(settings) {
    return settings.startWithFavorites || !settings.folders
}
