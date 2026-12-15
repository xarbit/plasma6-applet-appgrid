/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Visibility-state machine for GridPanel's main child views.
    Inputs are the live config / search / favorites flags; outputs
    are the booleans each consumer (`visible:` bindings, layout
    branches) reads. Splitting this out of GridPanel makes the
    five overlapping AND chains testable in isolation and keeps
    GridPanel free of the flag-juggling that used to live inline.
*/

import QtQuick

QtObject {
    // --- Inputs (set by GridPanel) ---

    // The daemon sizes its window from the panel, so it supports compact collapse;
    // the panel variant is owned by Plasma's popup sizing and does not.
    property bool sizeToContent: false
    property bool hideGridWhenEmpty: false
    property bool showCategoryBar: false
    property bool isSearching: false
    property bool isPrefixMode: false
    property bool isFavoritesActive: false
    // A section per category (the categoryView setting).
    property bool categorySections: false
    // The categories as folders (the categoryView setting): the kmenuedit
    // folder tree (issue #201).
    property bool categoryFolders: false

    // Mutable: lets the user pop the compact-mode grid open without
    // typing (Down arrow from the search bar, wheel-down). Falls back
    // to false on reset, on a new search session, or when the user
    // wheels up while the grid is revealed.
    property bool gridRevealed: false

    // --- Outputs (consumers bind to these) ---

    // True while compact mode is hiding the grid and category bar —
    // user has not yet typed and has not popped the grid open.
    readonly property bool emptyHidden: sizeToContent
                                        && hideGridWhenEmpty
                                        && !isSearching
                                        && !isPrefixMode
                                        && !gridRevealed

    readonly property bool catBarVisible: showCategoryBar
                                          && !isSearching
                                          && !isPrefixMode
                                          && !emptyHidden

    // Common gate: a grid is showable (not favourites / search / prefix / hidden).
    readonly property bool _gridShowable: !isFavoritesActive
                                          && !isSearching
                                          && !isPrefixMode
                                          && !emptyHidden

    // The kmenuedit folder tree: the categories as folders, All at the
    // top, a tab rooted at its category (#201).
    readonly property bool menuFolderVisible: _gridShowable && categoryFolders

    // The category sections.
    readonly property bool categorySectionsVisible: _gridShowable && categorySections && !categoryFolders

    readonly property bool appGridVisible: !isSearching
                                           && !isPrefixMode
                                           && !menuFolderVisible
                                           && !categorySectionsVisible
                                           && !emptyHidden

    readonly property bool searchResultsVisible: isSearching && !isPrefixMode

    // Any body view shows (a prefix view, the results or a grid): the panel's
    // body takes its height then, and the compact panel collapses without it.
    readonly property bool bodyVisible: isPrefixMode || searchResultsVisible || menuFolderVisible
                                        || categorySectionsVisible || appGridVisible
}
