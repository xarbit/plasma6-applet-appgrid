/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    What the launcher shows: the selected tab (Favorites, or a category, or
    All) and the applied search. The category bar displays this state and
    asks to change it; the apps model's filter follows from it in one call
    per change:

    - the favourites tab shows only favourites, a category filters the flat
      grid (the category sections scroll to it and the folder tree roots at
      it instead, so those leave the filter empty);
    - a search shows every app, whatever tab is open, and the selection
      comes back when the search is cleared — the selection itself
      never changes while searching, so there is nothing to save and restore;
    - a command for the terminal (t:) pushes no search text.

    categoryShown(name) says where to go each time a category is chosen or
    the launcher starts on one (#222) - also the same one again - so every
    view follows the same event: the folder tree roots there, the category
    sections scroll there. The start category is checked here: one the apps model
    does not have opens on All.

    Without All (General - Features), no category is the first one
    (shownCategory): the filter, the folder tree and the sections go there,
    as the category bar marks its first tab.
*/

import QtQuick

import "../js/searchtext.js" as SearchText

QtObject {
    id: state

    // --- Inputs ---

    property var appsModel: null
    // The field holds a command for the terminal, not a search.
    property bool isCommand: false
    // The selected category filters the grid (flat sorts); false in By
    // Category and the folder tree, where it scrolls or roots instead.
    property bool categoryFilters: true
    // None picked shows every app: true with an All tab and in the
    // category sections; false where the categories are the tabs
    // (Features.categoriesAreTheTabs), and the first stands for none.
    property bool noneShowsAll: true
    // The first category tab (CategoryBar.categoryList).
    property string firstCategory: ""
    // The category tabs (CategoryBar.categoryList). The chosen category's
    // tab gone - its last app hidden, with empty ones dropped - it is
    // dropped too: it filtered the grid to nothing, no tab lit (review
    // 2026-12-22, F2D3). An empty list is the bar not read yet.
    property var categoryTabs: []
    onCategoryTabsChanged: {
        if (category !== "" && categoryTabs.length > 0 && categoryTabs.indexOf(category) < 0)
            selectCategory("")
    }

    // --- State ---

    property bool favorites: false
    // The category's key (AppModel::categories); empty = All.
    property string category: ""
    property string searchText: ""

    // A lone space is none - it dropped the Favorites tab's filter and showed
    // every app (review 2026-12-14, B2-DS). The one rule: SearchText.
    readonly property bool searching: SearchText.isSearch(searchText) && !isCommand
    // The category shown: the chosen one, or without All the first. For
    // readers outside; inside, _shown() - a handler of its inputs may run
    // before this binding follows them.
    readonly property string shownCategory: _shown()
    function _shown() {
        return category !== "" || noneShowsAll ? category : firstCategory
    }

    // A category (empty: All) was chosen or started on.
    signal categoryShown(string key)

    // --- Changes ---

    // The favourites tab on or off; on also clears the category.
    function selectFavorites(active) {
        favorites = active
        if (active)
            category = ""
        _push()
    }

    // A category tab by key, or All for an empty @p key; leaves favourites.
    function selectCategory(key) {
        favorites = false
        category = key
        _push()
        categoryShown(_shown())
    }

    // The category sections scrolled to @p key: the tab follows, and nothing
    // moves or filters (a picked tab is selectCategory()).
    function followCategory(key) {
        if (!favorites)
            category = key
    }

    // The search the model filters with (deferred by the caller).
    function setSearchText(text) {
        searchText = text
        _push()
    }

    // Back to the start tab with no search: the favourites, or @p startCategory
    // where the apps model has it, else All.
    function reset(startWithFavorites, startCategory) {
        // A category's key (review 2026-12-13, Z1-DS), if the menu has it.
        const start = startCategory || ""
        const known = start !== "" && !!appsModel && appsModel.categories().indexOf(start) >= 0
        favorites = startWithFavorites
        category = !startWithFavorites && known ? start : ""
        searchText = ""
        _push()
        categoryShown(_shown())
    }

    // All switched on or off, or the categories just read without it: what
    // none chosen shows changed.
    onNoneShowsAllChanged: _noneChanged()
    onFirstCategoryChanged: if (!noneShowsAll) _noneChanged()
    function _noneChanged() {
        if (category !== "" || favorites)
            return
        _push()
        categoryShown(_shown())
    }

    onCategoryFiltersChanged: _push()
    onIsCommandChanged: _push()

    // Text, category and favourites go to the model together, so it filters
    // once per change.
    function _push() {
        if (!appsModel)
            return
        appsModel.setSearchState(isCommand ? "" : searchText,
                                 searching || favorites || !categoryFilters ? "" : _shown(),
                                 favorites && !searching)
    }
}
