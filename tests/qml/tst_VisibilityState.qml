/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Coverage for VisibilityState.qml — pins the five overlapping AND
    chains that decide which child view of GridPanel is shown.
*/

import QtQuick
import QtTest

TestCase {
    name: "VisibilityState"

    function make(props) {
        var c = Qt.createComponent("../../package/contents/ui/controllers/VisibilityState.qml")
        verify(c.status === Component.Ready, "component error: " + c.errorString())
        return c.createObject(null, props || {})
    }

    // --- default (no flags set) ---

    function test_defaultShowsAppGridOnly() {
        var v = make()
        verify(!v.emptyHidden)
        verify(!v.catBarVisible)        // showCategoryBar input is false
        verify(!v.categorySectionsVisible)  // categorySections input is false
        verify(v.appGridVisible)
        verify(!v.searchResultsVisible)
    }

    function test_defaultWithCategoryBarShowsBoth() {
        var v = make({ showCategoryBar: true })
        verify(v.catBarVisible)
        verify(v.appGridVisible)
    }

    // --- searching takes over ---

    function test_searchingHidesEverythingButSearchResults() {
        var v = make({ showCategoryBar: true, isSearching: true })
        verify(!v.catBarVisible)
        verify(!v.appGridVisible)
        verify(!v.categorySectionsVisible)
        verify(v.searchResultsVisible)
    }

    function test_searchResultsHiddenByPrefixMode() {
        // Prefix mode (e.g. ":foo") outranks search results — the
        // prefix view replaces both; the visibility object reports
        // search and grid both off.
        var v = make({ isSearching: true, isPrefixMode: true })
        verify(!v.searchResultsVisible)
        verify(!v.appGridVisible)
    }

    // --- by-category sort swaps app grid for the category grid ---

    function test_categorySortShowsCategoryGrid() {
        var v = make({ categorySections: true })
        verify(v.categorySectionsVisible)
        verify(!v.appGridVisible)
    }

    function test_categorySortInFavoritesFallsBackToAppGrid() {
        // Favorites view always uses the flat app grid even under
        // by-category sort, so the user can drag-reorder freely.
        var v = make({ categorySections: true, isFavoritesActive: true })
        verify(!v.categorySectionsVisible)
        verify(v.appGridVisible)
    }

    // --- folder tree (#201): the categories as folders, All included ---

    function test_categoryFoldersShowTheTree() {
        var v = make({ categoryFolders: true })
        verify(v.menuFolderVisible)
        verify(!v.categorySectionsVisible)
        verify(!v.appGridVisible)
    }

    function test_theFoldersWinOverTheSections() {
        var v = make({ categorySections: true, categoryFolders: true })
        verify(v.menuFolderVisible)
        verify(!v.categorySectionsVisible)
    }

    function test_flatIsTheGrid() {
        var v = make({})
        verify(v.appGridVisible)
        verify(!v.menuFolderVisible)
        verify(!v.categorySectionsVisible)
    }

    // --- hideGridWhenEmpty (compact mode) ---

    function test_compactModeHidesEverythingUntilRevealed() {
        // Compact collapse only applies to the daemon (sizeToContent).
        var v = make({ sizeToContent: true, hideGridWhenEmpty: true, showCategoryBar: true })
        verify(v.emptyHidden)
        verify(!v.catBarVisible)
        verify(!v.appGridVisible)
        verify(!v.categorySectionsVisible)
        verify(!v.searchResultsVisible)
        verify(!v.bodyVisible, "compact: no body")
        v.isPrefixMode = true
        v.isSearching = true
        verify(v.bodyVisible, "a prefix view shows even in compact mode")
    }

    function test_bodyShowsWithAnyView() {
        verify(make().bodyVisible, "the app grid")
        verify(make({ isSearching: true }).bodyVisible, "the results")
        verify(make({ categorySections: true }).bodyVisible, "the sections")
        verify(make({ categoryFolders: true }).bodyVisible, "the menu folders")
    }

    function test_compactModeRevealedShowsGrid() {
        var v = make({
            sizeToContent: true,
            hideGridWhenEmpty: true,
            showCategoryBar: true,
            gridRevealed: true
        })
        verify(!v.emptyHidden)
        verify(v.appGridVisible)
        verify(v.catBarVisible)
    }

    function test_compactModeIgnoredInPanelVariant() {
        // The panel variant is owned by Plasma's popup sizing (sizeToContent off),
        // so hide-when-empty compact collapse stays off there even if toggled.
        var v = make({
            sizeToContent: false,
            hideGridWhenEmpty: true,
            showCategoryBar: true
        })
        verify(!v.emptyHidden)
        verify(v.appGridVisible)
    }

    function test_searchingPiercesCompactMode() {
        var v = make({ hideGridWhenEmpty: true, isSearching: true })
        verify(!v.emptyHidden)
        verify(v.searchResultsVisible)
    }
}
