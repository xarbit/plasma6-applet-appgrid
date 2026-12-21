/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Where the launcher's bars stand (#221): the stored order read, what shows,
    the dividers between it and the room it takes.
*/

import QtQuick
import QtTest

import "../../package/contents/ui/controllers"
import "../../package/contents/ui/js/barplacement.js" as Placement

TestCase {
    id: testCase
    name: "BarPlacement"

    Component {
        id: barsComponent
        BarPlacement {
            stored: ["search", "categories", "apps", "actions"]
            categories: true
            categoriesShown: true
            heights: ({ search: 40, categories: 30, actions: 20 })
            spacing: 8
        }
    }
    function make(props) { return createTemporaryObject(barsComponent, testCase, props || {}) }

    function test_theStoredOrder_data() {
        return [
            { tag: "nothing stored", stored: [], order: "search categories apps actions" },
            { tag: "not even a list", stored: undefined, order: "search categories apps actions" },
            { tag: "as the user has it", stored: ["actions", "apps", "categories", "search"], order: "actions apps categories search" },
            { tag: "unknown and twice", stored: ["dock", "apps", "search", "apps", "categories", "actions"], order: "apps search categories actions" },
            { tag: "the line is missing", stored: ["search", "categories", "actions"], order: "search categories apps actions" },
            { tag: "a bar is missing", stored: ["apps", "search", "actions"], order: "apps search categories actions" },
        ]
    }
    function test_theStoredOrder(data) {
        compare(Placement.order(data.stored).join(" "), data.order)
    }

    function test_whatShowsAndItsDividers_data() {
        return [
            { tag: "as ever", props: {}, shown: "search categories apps", dividers: "search categories" },
            { tag: "no category bar", props: { categories: false, categoriesShown: false }, shown: "search apps", dividers: "search" },
            { tag: "searching", props: { categoriesShown: false }, shown: "search apps", dividers: "search" },
            { tag: "actions below", props: { actionsBeside: false, actions: true }, shown: "search categories apps actions", dividers: "search categories apps" },
            { tag: "no action to show", props: { actionsBeside: false }, shown: "search categories apps", dividers: "search categories" },
            { tag: "all below", props: { stored: ["apps", "categories", "search", "actions"], actionsBeside: false, actions: true },
              shown: "apps categories search actions", dividers: "apps categories search" },
            // Beyond the search field the category bar stays while searching.
            { tag: "searching, the bar above the field", props: { stored: ["categories", "search", "apps"], categoriesShown: false },
              shown: "categories search apps", dividers: "categories search" },
            { tag: "searching, the bar below the field", props: { stored: ["apps", "search", "categories"], categoriesShown: false },
              shown: "apps search categories", dividers: "apps search" },
            { tag: "searching, the bar on the other side", props: { stored: ["categories", "apps", "search"], categoriesShown: false },
              shown: "apps search", dividers: "apps" },
            { tag: "compact, closed", props: { stored: ["categories", "apps", "search"], searchFirst: true, categoriesShown: false, bodyShown: false },
              shown: "search", dividers: "" },
            { tag: "compact, open", props: { stored: ["categories", "apps", "search"], searchFirst: true },
              shown: "search categories apps", dividers: "search categories" },
        ]
    }
    function test_whatShowsAndItsDividers(data) {
        const bars = make(data.props)
        compare(bars.shown.join(" "), data.shown)
        compare(bars.dividers.join(" "), data.dividers)
        // Each part and its divider in rows of their own, from top to bottom.
        for (let i = 1; i < bars.parts.length; ++i)
            verify(bars.rowOf(bars.parts[i]) >= bars.rowOf(bars.parts[i - 1]) + 3)
    }

    function test_theRoomItTakes() {
        const bars = make()
        // 40 + 30, two dividers, and the four spacings between five rows.
        compare(bars.fullHeight, 40 + 30 + 2 + 4 * 8)
        compare(bars.shownHeight, bars.fullHeight)
        bars.categoriesShown = false
        compare(bars.shownHeight, 40 + 1 + 2 * 8)
        compare(bars.fullHeight, 40 + 30 + 2 + 4 * 8)
    }

    function test_theSearchBelow() {
        const bars = make({ stored: ["apps", "search"] })
        verify(bars.searchBelow)
        bars.searchFirst = true
        verify(!bars.searchBelow, "compact mode keeps it at the top")
    }

    // Moved while the actions stand beside the search field: they keep the
    // place they had.
    function test_movedWithoutTheActions() {
        compare(Placement.moved(["actions", "search", "categories", "apps"], ["categories", "search", "apps"]).join(" "), "actions categories search apps")
        compare(Placement.moved([], ["categories", "apps", "search"]).join(" "), "categories apps search actions")
        compare(Placement.moved([], ["actions", "apps", "search", "categories"]).join(" "), "actions apps search categories")
    }
}
