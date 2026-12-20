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
    function rowState(overrides) {
        return Object.assign({ enabled: true, searching: false, filtered: false, recentCount: 3,
                               insideFolder: false, startWithFavorites: true, favoritesActive: true }, overrides || {})
    }

    function test_withTheFavourites() {
        verify(RecentsRow.shown(rowState()))
        verify(!RecentsRow.shown(rowState({ favoritesActive: false })), "not with All")
    }

    function test_withAll() {
        const all = { startWithFavorites: false, favoritesActive: false }
        verify(RecentsRow.shown(rowState(all)))
        verify(!RecentsRow.shown(rowState(Object.assign({}, all, { favoritesActive: true }))), "not in Favorites")
    }

    function test_neverInsideAFolder() {
        verify(!RecentsRow.shown(rowState({ insideFolder: true })))
        verify(!RecentsRow.shown(rowState({ startWithFavorites: false, favoritesActive: false, insideFolder: true })))
    }

    function test_neverWhileSearchingFilteredDisabledOrEmpty() {
        verify(!RecentsRow.shown(rowState({ searching: true })))
        verify(!RecentsRow.shown(rowState({ filtered: true })))
        verify(!RecentsRow.shown(rowState({ enabled: false })))
        verify(!RecentsRow.shown(rowState({ recentCount: 0 })))
    }

    // Whether the row can show anywhere with these settings: the settings
    // page offers "Show recently used" only then. Any sort order; the menu
    // folders have no row - with "Start with favorites" the favourites have
    // it (review 2026-12-15, F11-SO).
    function test_possibleWithTheSettings_data() {
        return [
            { tag: "one grid or titles", folders: false, favorites: false, possible: true },
            { tag: "folders", folders: true, favorites: false, possible: false },
            { tag: "folders, start with favorites", folders: true, favorites: true, possible: true },
        ]
    }
    function test_possibleWithTheSettings(data) {
        compare(RecentsRow.possible({ folders: data.folders, startWithFavorites: data.favorites }), data.possible)
    }
}
