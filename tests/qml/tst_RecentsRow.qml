/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    When the Recently Used row shows above the app grid (recentsrow.js):
    with the favourites or with All by the "Start with favorites" setting,
    never while searching, filtered, inside an open folder or empty.
*/

import QtQuick
import QtTest

import "../../package/contents/ui/js/recentsrow.js" as RecentsRow

TestCase {
    name: "RecentsRow"

    // The favourites tab with "Start with favorites": the row shows.
    function state(overrides) {
        return Object.assign({ enabled: true, searching: false, filtered: false, recentCount: 3,
                               insideFolder: false, startWithFavorites: true, favoritesActive: true,
                               mostUsed: false }, overrides || {})
    }

    function test_withTheFavourites() {
        verify(RecentsRow.shown(state()))
        verify(!RecentsRow.shown(state({ favoritesActive: false })), "not with All")
        verify(RecentsRow.shown(state({ mostUsed: true })), "any sort order")
    }

    function test_withAll() {
        const all = { startWithFavorites: false, favoritesActive: false }
        verify(RecentsRow.shown(state(all)))
        verify(!RecentsRow.shown(state(Object.assign({}, all, { mostUsed: true }))), "Most used has them on top")
        verify(!RecentsRow.shown(state(Object.assign({}, all, { favoritesActive: true }))), "not in Favorites")
    }

    function test_neverInsideAFolder() {
        verify(!RecentsRow.shown(state({ insideFolder: true })))
        verify(!RecentsRow.shown(state({ startWithFavorites: false, favoritesActive: false, insideFolder: true })))
    }

    function test_neverWhileSearchingFilteredDisabledOrEmpty() {
        verify(!RecentsRow.shown(state({ searching: true })))
        verify(!RecentsRow.shown(state({ filtered: true })))
        verify(!RecentsRow.shown(state({ enabled: false })))
        verify(!RecentsRow.shown(state({ recentCount: 0 })))
    }
}
