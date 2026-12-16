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
                               insideFolder: false, startWithFavorites: true, favoritesActive: true,
                               mostUsed: false }, overrides || {})
    }

    function test_withTheFavourites() {
        verify(RecentsRow.shown(rowState()))
        verify(!RecentsRow.shown(rowState({ favoritesActive: false })), "not with All")
        verify(RecentsRow.shown(rowState({ mostUsed: true })), "any sort order")
    }

    function test_withAll() {
        const all = { startWithFavorites: false, favoritesActive: false }
        verify(RecentsRow.shown(rowState(all)))
        verify(!RecentsRow.shown(rowState(Object.assign({}, all, { mostUsed: true }))), "Most used has them on top")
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
    // page offers "Show recently used" only then. Most used hides it in the
    // flat grid only; the category titles always have it; the menu folders
    // none - with "Start with favorites" the favourites have it (review
    // 2026-12-15, F11-SO).
    function test_possibleWithTheSettings_data() {
        return [
            { tag: "flat, A-Z", flat: true, folders: false, mostUsed: false, favorites: false, possible: true },
            { tag: "flat, Most used", flat: true, folders: false, mostUsed: true, favorites: false, possible: false },
            { tag: "flat, Most used, start with favorites", flat: true, folders: false, mostUsed: true, favorites: true, possible: true },
            { tag: "titles, Most used (not theirs)", flat: false, folders: false, mostUsed: true, favorites: false, possible: true },
            { tag: "folders", flat: false, folders: true, mostUsed: false, favorites: false, possible: false },
            { tag: "folders, start with favorites", flat: false, folders: true, mostUsed: true, favorites: true, possible: true },
        ]
    }
    function test_possibleWithTheSettings(data) {
        compare(RecentsRow.possible({ flat: data.flat, folders: data.folders, mostUsed: data.mostUsed,
                                      startWithFavorites: data.favorites }), data.possible)
    }
}
