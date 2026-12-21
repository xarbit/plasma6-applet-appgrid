/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Where the launcher's bars stand around the apps (#221), for the panel's
    layout: each part's row, what shows, its dividers and how much room it all
    takes. The rule itself is js/barplacement.js.
*/

import QtQuick

import "../js/barplacement.js" as Placement

QtObject {
    id: bars

    // --- Inputs (set by GridPanel) ---

    // The settings barPlacement and actionsBesideSearch.
    property var stored: []
    property bool actionsBeside: true
    // Compact mode: the search field first, the apps open below it.
    property bool searchFirst: false
    // The launcher has a category bar, and it shows now (not searching).
    property bool categories: false
    property bool categoriesShown: false
    // There are actions to show.
    property bool actions: false
    // A view shows, not the search field alone (compact mode).
    property bool bodyShown: true
    // How high each bar is: { search, categories, actions }.
    property var heights: ({ search: 0, categories: 0, actions: 0 })
    property real dividerHeight: 1
    property real spacing: 0

    // --- What follows ---

    readonly property var parts: Placement.parts({ stored: stored, actionsBeside: actionsBeside, searchFirst: searchFirst })
    readonly property bool searchBelow: Placement.searchBelow(parts)

    // All there is while the apps show, and what shows now. The category bar
    // stays, unused, where it stands beyond the search field: without it the
    // field would jump at the first letter.
    readonly property var _all: parts.filter(part => part === "categories" ? categories : part === "actions" ? actions : true)
    readonly property var shown: !bodyShown ? ["search"]
        : _all.filter(part => part !== "categories" || categoriesShown || Placement.beyondSearch(parts, part))
    // The parts with a divider after them.
    readonly property var dividers: Placement.dividers(shown)

    // The layout rounds a divider up to a whole pixel.
    readonly property real fullHeight: Placement.chromeHeight(_all, heights, Math.ceil(dividerHeight), spacing)
    readonly property real shownHeight: Placement.chromeHeight(shown, heights, Math.ceil(dividerHeight), spacing)

    // The layout row of a part, the one before it and the one after it (its
    // divider) kept for it alone; one that is nowhere after all others.
    function rowOf(part) {
        const at = parts.indexOf(part)
        return (at < 0 ? parts.length : at) * 3 + 1
    }
}
