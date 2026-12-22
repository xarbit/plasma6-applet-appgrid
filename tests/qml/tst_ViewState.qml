/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Coverage for ViewState.qml — the selected tab and applied search, and
    the apps model filter that follows from them: one model call per change,
    the selection kept through a search, and the category filtering only
    the flat sorts.
*/

import QtQuick
import QtTest

TestCase {
    name: "ViewState"

    // Fake AppFilterModel: the one call the view state makes.
    Component {
        id: fakeModelComponent
        QtObject {
            property string filterCategory: ""
            property bool showFavoritesOnly: false
            property string searchText: ""
            property int stateCalls: 0
            property var categoryList: ["Development", "Games"]
            // The categories by key, as the model gives them.
            function categories() { return categoryList }
            function setSearchState(text, category, favoritesOnly) {
                searchText = text
                filterCategory = category
                showFavoritesOnly = favoritesOnly
                stateCalls++
            }
        }
    }

    function build(props) {
        var model = fakeModelComponent.createObject(null)
        var c = Qt.createComponent("../../package/contents/ui/controllers/ViewState.qml")
        verify(c.status === Component.Ready, "component error: " + c.errorString())
        var p = props || {}
        p.appsModel = model
        var state = c.createObject(null, p)
        model.stateCalls = 0
        return { state: state, model: model }
    }

    // --- selection ---

    function test_categoryFiltersFlatSorts() {
        var f = build()
        f.state.selectCategory("Development")
        compare(f.model.filterCategory, "Development")
        compare(f.model.showFavoritesOnly, false)
        compare(f.state.category, "Development")
    }

    // The chosen category's tab gone (its last app hidden): the category
    // goes, and All shows (review 2026-12-22, F2D3).
    function test_aCategoryWhoseTabWentIsDropped() {
        var f = build({ categoryTabs: ["Development", "Games"] })
        f.state.selectCategory("Games")
        compare(f.model.filterCategory, "Games")
        f.state.categoryTabs = ["Development", "Games", "Office"]
        compare(f.state.category, "Games", "another tab came: kept")
        f.state.categoryTabs = ["Development"]
        compare(f.state.category, "")
        compare(f.model.filterCategory, "")
    }

    // Without All (General - Features): none chosen is the first category,
    // for the filter and for the views that follow categoryShown - on a
    // reset, and when the categories are only read later.
    function test_withoutAllNoneIsTheFirstCategory() {
        var f = build({ noneShowsAll: false })
        var shown = []
        f.state.categoryShown.connect(key => shown.push(key))
        f.state.reset(false, "")
        compare(f.model.filterCategory, "", "no categories yet")
        f.state.firstCategory = "Development"
        compare(f.model.filterCategory, "Development")
        compare(shown[shown.length - 1], "Development")
        f.state.selectCategory("Games")
        compare(f.model.filterCategory, "Games")
        f.state.selectCategory("")
        compare(f.model.filterCategory, "Development")
        compare(shown[shown.length - 1], "Development")
        // All on again: none is All.
        f.state.noneShowsAll = true
        compare(f.model.filterCategory, "")
        compare(shown[shown.length - 1], "")
        f.state.noneShowsAll = false
        compare(f.model.filterCategory, "Development")
        // The favourites are not a category: they stay.
        f.state.selectFavorites(true)
        compare(f.model.showFavoritesOnly, true)
        compare(f.model.filterCategory, "")
        f.state.destroy(); f.model.destroy()
    }

    function test_categoryDoesNotFilterSectionsOrFolders() {
        var f = build({ categoryFilters: false })
        f.state.selectCategory("Development")
        compare(f.state.category, "Development")
        compare(f.model.filterCategory, "")
    }

    function test_favoritesClearTheCategory() {
        var f = build()
        f.state.selectCategory("Development")
        f.state.selectFavorites(true)
        compare(f.state.favorites, true)
        compare(f.state.category, "")
        compare(f.model.showFavoritesOnly, true)
        compare(f.model.filterCategory, "")
    }

    function test_categoryLeavesFavorites() {
        var f = build()
        f.state.selectFavorites(true)
        f.state.selectCategory("Games")
        compare(f.state.favorites, false)
        compare(f.model.showFavoritesOnly, false)
        compare(f.model.filterCategory, "Games")
    }

    function test_sortChangeRefilters() {
        var f = build()
        f.state.selectCategory("Development")
        f.state.categoryFilters = false
        compare(f.model.filterCategory, "")
        f.state.categoryFilters = true
        compare(f.model.filterCategory, "Development")
    }

    // --- search ---

    function test_aSearchShowsEveryAppAndKeepsTheSelection() {
        var f = build()
        f.state.selectCategory("Development")
        f.state.setSearchText("fire")
        compare(f.model.searchText, "fire")
        compare(f.model.filterCategory, "")
        compare(f.model.showFavoritesOnly, false)
        compare(f.state.category, "Development")

        f.state.setSearchText("")
        compare(f.model.filterCategory, "Development")
        compare(f.model.searchText, "")
    }

    // A lone space is no search: the Favorites tab keeps its filter and the
    // category its own (review 2026-12-14, B2-DS).
    function test_aLoneSpaceKeepsTheTabsFilter() {
        var f = build()
        f.state.selectFavorites(true)
        f.state.setSearchText(" ")
        verify(!f.state.searching)
        compare(f.model.showFavoritesOnly, true)
        var g = build()
        g.state.selectCategory("Development")
        g.state.setSearchText("  ")
        compare(g.model.filterCategory, "Development")
    }

    function test_aSearchKeepsTheFavoritesTab() {
        var f = build()
        f.state.selectFavorites(true)
        f.state.setSearchText("fire")
        compare(f.model.showFavoritesOnly, false)
        compare(f.state.favorites, true)
        f.state.setSearchText("")
        compare(f.model.showFavoritesOnly, true)
    }

    // --- a command for the terminal ---

    function test_aCommandPushesNoSearch() {
        var f = build({ isCommand: true })
        f.state.selectCategory("Development")
        f.state.setSearchText(":echo hi")
        compare(f.model.searchText, "")
        compare(f.model.filterCategory, "Development")
    }

    function test_prefixToNormalSearchRelaxesThenRestores() {
        var f = build({ isCommand: true })
        f.state.selectCategory("Development")
        f.state.setSearchText("?help")
        compare(f.model.filterCategory, "Development")

        f.state.isCommand = false
        f.state.setSearchText("fire")
        compare(f.model.filterCategory, "")
        compare(f.model.searchText, "fire")

        f.state.setSearchText("")
        compare(f.model.filterCategory, "Development")
    }

    // --- reset ---

    function test_resetGoesToTheStartTab() {
        var f = build()
        f.state.selectCategory("Development")
        f.state.setSearchText("fire")
        f.state.reset(true)
        compare(f.state.favorites, true)
        compare(f.state.category, "")
        compare(f.model.searchText, "")
        compare(f.model.showFavoritesOnly, true)
    }

    // The start category where the model has it, else All; every start and
    // every choice - the same one again too - says where to go (#222). The
    // view state holds the key, whatever the category's name (Z1-DS).
    // The sections scrolled: the tab follows, and nothing jumps or filters.
    function test_followingTheScrollingMovesNothing() {
        var f = build()
        var shown = []
        f.state.categoryShown.connect(name => shown.push(name))
        const calls = f.model.stateCalls
        f.state.followCategory("Games")
        compare(f.state.category, "Games")
        compare(shown.length, 0, "no jump")
        compare(f.model.stateCalls, calls, "no filter")
        f.state.selectFavorites(true)
        f.state.followCategory("Development")
        compare(f.state.category, "", "the favourites keep no category")
    }

    function test_resetStartsOnAKnownCategory() {
        var f = build()
        var shown = []
        f.state.categoryShown.connect(name => shown.push(name))
        f.state.reset(false, "Games")
        compare(f.state.category, "Games")
        compare(f.model.filterCategory, "Games")
        f.state.reset(false, "Spiele")
        compare(f.state.category, "", "not a key the menu has: All")
        f.state.reset(true, "Games")
        compare(f.state.category, "", "the favourites win")
        compare(f.state.favorites, true)
        f.state.selectCategory("Games")
        f.state.selectCategory("Games")
        compare(shown.join(","), "Games,,,Games,Games")
    }

    // --- one model call per change ---

    function test_eachChangeIsOneModelCall() {
        var f = build()
        f.state.selectFavorites(true)
        compare(f.model.stateCalls, 1)
        f.state.setSearchText("fire")
        compare(f.model.stateCalls, 2)
        f.state.setSearchText("")
        compare(f.model.stateCalls, 3)
        f.state.selectCategory("Games")
        compare(f.model.stateCalls, 4)
    }

    function test_handlesNullModel() {
        var c = Qt.createComponent("../../package/contents/ui/controllers/ViewState.qml")
        var state = c.createObject(null, {})
        state.selectCategory("Development")
        state.setSearchText("fire")
        compare(state.category, "Development")
        compare(state.searching, true)
    }
}
