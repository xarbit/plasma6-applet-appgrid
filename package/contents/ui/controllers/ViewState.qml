/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    What the launcher shows: the selected tab (Favorites, or a category, or
    All) and the applied search. The category bar displays this state and
    asks to change it; the apps model's filter follows from it in one call
    per change:

    - the favourites tab shows only favourites, a category filters the flat
      sorts (By Category scrolls to it and the folder tree roots at it
      instead, so those leave the filter empty);
    - with "Search across all apps" on, a search shows every app and the
      selection comes back when the search is cleared — the selection itself
      never changes while searching, so there is nothing to save and restore;
    - a prefix mode (t:, c:, …) pushes no search text.

    categoryShown(name) says where to go each time a category is chosen or
    the launcher starts on one (#222) - also the same one again - so every
    view follows the same event: the folder tree roots there, By Category
    scrolls there. The start category is checked here: one the apps model
    does not have opens on All.
*/

import QtQuick

import "../js/searchtext.js" as SearchText

QtObject {
    id: state

    // --- Inputs ---

    property var appsModel: null
    // "Search across all apps" (cfg.searchAll).
    property bool searchAll: true
    // The field holds a prefix-mode command, not a search.
    property bool isPrefixMode: false
    // The selected category filters the grid (flat sorts); false in By
    // Category and the folder tree, where it scrolls or roots instead.
    property bool categoryFilters: true

    // --- State ---

    property bool favorites: false
    // Empty = All.
    property string category: ""
    property string searchText: ""

    // A lone space is none - it dropped the Favorites tab's filter and showed
    // every app (review 2026-12-14, B2-DS). The one rule: SearchText.
    readonly property bool searching: SearchText.isSearch(searchText) && !isPrefixMode

    // A category (empty: All) was chosen or started on.
    signal categoryShown(string name)

    // --- Changes ---

    // The favourites tab on or off; on also clears the category.
    function selectFavorites(active) {
        favorites = active
        if (active)
            category = ""
        _push()
    }

    // A category tab, or All for an empty @p name; leaves favourites.
    function selectCategory(name) {
        favorites = false
        category = name
        _push()
        categoryShown(name)
    }

    // The search the model filters with (deferred by the caller).
    function setSearchText(text) {
        searchText = text
        _push()
    }

    // Back to the start tab with no search: the favourites, or @p startCategory
    // where the apps model has it, else All.
    function reset(startWithFavorites, startCategory) {
        // A stored key (review 2026-12-13, Z1-DS), or a name stored before
        // keys: either names a category the current mode has, or none.
        const stored = startCategory || ""
        const byKey = stored !== "" && !!appsModel && appsModel.categoryForKey ? appsModel.categoryForKey(stored) : ""
        const start = byKey || stored
        const known = start !== "" && !!appsModel && appsModel.categories().indexOf(start) >= 0
        favorites = startWithFavorites
        category = !startWithFavorites && known ? start : ""
        searchText = ""
        _push()
        categoryShown(category)
    }

    onCategoryFiltersChanged: _push()
    onSearchAllChanged: _push()
    onIsPrefixModeChanged: _push()

    // Text, category and favourites go to the model together, so it filters
    // once per change.
    function _push() {
        if (!appsModel)
            return
        const relaxed = searching && searchAll
        appsModel.setSearchState(isPrefixMode ? "" : searchText,
                                 relaxed || favorites || !categoryFilters ? "" : category,
                                 favorites && !relaxed)
    }
}
