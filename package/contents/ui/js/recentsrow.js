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
//   mostUsed           the grid sorts by "Most used"
//
// With startWithFavorites on, the recents belong to the Favorites tab;
// off, to All, unless it sorts by Most used (the frequent apps are at its
// top already). Never while searching, filtered, inside a folder - the
// folder is what the grid shows - or with nothing to show.
function shown(state) {
    if (!state.enabled || state.searching || state.filtered || state.insideFolder || state.recentCount === 0)
        return false
    if (state.startWithFavorites)
        return state.favoritesActive
    if (state.mostUsed)
        return false
    return !state.favoritesActive
}

// Whether the row can show anywhere with these settings - the settings
// page offers "Show recently used" only then. @p settings:
//   flat, folders      how the apps show (the category titles: neither)
//   mostUsed           the sort setting says "Most used"
//   startWithFavorites the "Start with favorites" setting
// The sort is the flat grid's: it hides the row there only. The category
// titles always have the row; the menu folders none, so only the
// favourites can (review 2026-12-15, F11-SO).
function possible(settings) {
    if (settings.startWithFavorites)
        return true
    if (settings.folders)
        return false
    return !(settings.flat && settings.mostUsed)
}
