/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    The category tabs follow the menu tree at once: its order, a tab gone
    with its group, a tab with no group in its place.
*/

import QtQuick
import QtTest

import "../../package/contents/ui/js/categorytabs.js" as CategoryTabs

TestCase {
    name: "CategoryTabs"

    readonly property var paths: ({ Games: "Games", Office: "Office/", Other: "", Help: "Help/" })
    function pathOf(key) { return paths[key] || "" }

    function test_arrange() {
        const keys = ["Games", "Other", "Office", "Help"]
        compare(CategoryTabs.arrange(keys, pathOf, null), keys, "no tree: as they are")
        const groups = [{ path: "Help/" }, { path: "Office/" }, { path: "Games/" }]
        compare(CategoryTabs.arrange(keys, pathOf, groups), ["Help", "Other", "Office", "Games"], "the root's apps keep their place")
        compare(CategoryTabs.arrange(keys, pathOf, [{ path: "Office/" }, { path: "Games/" }]), ["Office", "Other", "Games"], "Help's group gone")
    }

    function test_groupOf() {
        const groups = [{ path: "Games/", name: "Spiele", icon: "joystick" }]
        compare(CategoryTabs.groupOf("Games", pathOf, groups).name, "Spiele")
        compare(CategoryTabs.groupOf("Other", pathOf, groups), null)
        compare(CategoryTabs.groupOf("Games", pathOf, null), null)
    }
}
