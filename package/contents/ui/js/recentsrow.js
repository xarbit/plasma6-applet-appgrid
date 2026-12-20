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
//   onFavorites        the recents belong to the Favorites tab
//                      (Features.recentsOnFavorites)
//   favoritesActive    the Favorites tab is shown
//
// On the Favorites tab, or on All, whatever its sort: the last used are
// not the most used.
// Never while searching, filtered, inside a folder - the folder is what
// the grid shows - or with nothing to show.
function shown(state) {
    if (!state.enabled || state.searching || state.filtered || state.insideFolder || state.recentCount === 0)
        return false
    if (state.onFavorites)
        return state.favoritesActive
    return !state.favoritesActive
}
