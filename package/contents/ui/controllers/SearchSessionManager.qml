/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Coordinates the temporary filter relaxation that runs while the
    user is searching. With "Search across all apps" on, typing a
    query clears the active category + favorites filter so results
    aren't constrained to the current view; clearing the query
    restores whatever filter was active before. Lives here instead
    of inside SearchBar so SearchBar stops reaching across into
    panel.appsModel / categoryBar to do the swap.
*/

import QtQuick

QtObject {
    id: session

    // --- Inputs (bound by GridPanel) ---

    property var appsModel: null
    property Item categoryBar: null
    property bool searchAll: true
    property bool isPrefixMode: false

    // --- Internal save/restore state ---

    property string _savedCategory: ""
    property bool _savedFavorites: false
    property bool _filtersCleared: false

    // Called by SearchBar on every text change. Swaps the model's
    // filters when search starts and restores them when search ends.
    // Also pushes the search text into the model (or clears it in
    // prefix mode). No-op for the runner debounce / KRunner side —
    // SearchBar still owns that.
    //
    // inPrefix: the prefix mode of `text`. Pass it from a text-changed
    // handler, where the isPrefixMode binding still holds the previous
    // text's mode; leaving a prefix ("t:" -> "t") would otherwise clear the
    // model's search text and list every app.
    function update(text, inPrefix) {
        const prefix = inPrefix === undefined ? isPrefixMode : inPrefix
        // Trimmed: a lone space is no search - it dropped the Favorites tab's
        // and the category's filter (port of main c5cdf4f).
        const searching = text.trim().length > 0 && !prefix

        if (searching && searchAll && !_filtersCleared) {
            _savedCategory = appsModel ? appsModel.filterCategory : ""
            _savedFavorites = categoryBar ? categoryBar.favoritesActive : false
            if (appsModel) {
                appsModel.filterCategory = ""
                appsModel.showFavoritesOnly = false
            }
            _filtersCleared = true
        } else if (!searching && _filtersCleared) {
            if (appsModel) {
                appsModel.filterCategory = _savedCategory
                appsModel.showFavoritesOnly = _savedFavorites
            }
            if (categoryBar)
                categoryBar.favoritesActive = _savedFavorites
            _filtersCleared = false
        }

        if (appsModel)
            appsModel.searchText = prefix ? "" : text
    }
}
