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
// Whether @p text is a search: blank is none. ViewState.searching trims the
// same way (review 2026-12-14, B2-DS); the app grid read the text untrimmed,
// and one space hid the row (second round, Z1-DS).
function isSearch(text) {
    return !!text && text.trim().length > 0
}

function shown(state) {
    if (!state.enabled || state.searching || state.filtered || state.insideFolder || state.recentCount === 0)
        return false
    if (state.startWithFavorites)
        return state.favoritesActive
    if (state.mostUsed)
        return false
    return !state.favoritesActive
}
