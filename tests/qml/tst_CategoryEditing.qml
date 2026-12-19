/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    The category tabs' edits while the menu is arranged in AppGrid: a tab
    moved along the bar, an app or a category tile dropped on one, the tree's
    categories handed to the bar - and none of it while not arranged.
*/

import QtQuick
import QtTest

import "../../package/contents/ui/controllers"

TestCase {
    id: testCase
    name: "CategoryEditing"

    QtObject {
        id: treeStub
        property bool editable: true
        property string currentPath: "Games/"
        property var categories: [{ path: "Games/", name: "Games", icon: "" }]
        property var calls: []
        function acceptsApps(path) { return path !== "Lost/" }
        function moveApps(sids, from, to) { calls.push("apps " + sids.join(",") + " " + from + " " + to); return true }
        function moveGroup(path, into) { calls.push("move " + path + " " + into); return into + "x/" }
        function placeGroup(path, before) { calls.push("place " + path + " " + before); return true }
    }
    // "Other": the root's apps, no group of the menu.
    readonly property var appsStub: ({ categoryMenuPath: key => key === "Other" ? "" : key })

    Component {
        id: editingComponent
        CategoryEditing {}
    }
    function make(extra) {
        treeStub.calls = []
        treeStub.editable = true
        return createTemporaryObject(editingComponent, testCase,
                                     Object.assign({ appsModel: appsStub, menuTree: treeStub, menuGroupsShown: true }, extra || {}))
    }

    function test_theTabsGroups() {
        const editing = make()
        compare(editing.groupOf("Games"), "Games/")
        compare(editing.groupOf("Other"), "")
        compare(editing.categories, treeStub.categories)
        treeStub.editable = false
        verify(!editing.editable)
        compare(editing.categories, null, "not arranged: the bar keeps the apps' model's")
    }

    // A tab dragged along the bar: placed before the one it was let go at,
    // or last; not before a tab with no group; only while arranged.
    function test_aTabIsMoved() {
        const editing = make()
        verify(editing.moveTab("Games", "Office"))
        verify(editing.moveTab("Games", ""))
        verify(!editing.moveTab("Games", "Other"), "no place")
        verify(!editing.moveTab("Other", "Games"), "no group to move")
        verify(!editing.moveTab("Games", "Games"))
        compare(treeStub.calls, ["place Games/ Office/", "place Games/ "])
        treeStub.editable = false
        verify(!editing.moveTab("Games", "Office"))
    }

    // Move Left / Move Right along the bar's order: before the left
    // neighbour, or the right one before it; nothing past an end.
    function test_moveAlong() {
        const editing = make()
        const tabs = ["Office", "Games", "Help"]
        compare(editing.neighbours("Games", tabs), { left: "Office/", right: "Help/" })
        compare(editing.neighbours("Office", tabs).left, "")
        compare(editing.neighbours("Help", tabs).right, "")
        verify(editing.moveAlong("Games", tabs, -1))
        verify(editing.moveAlong("Games", tabs, 1))
        verify(!editing.moveAlong("Office", tabs, -1))
        verify(!editing.moveAlong("Help", tabs, 1))
        compare(treeStub.calls, ["place Games/ Office/", "place Help/ Games/"])
    }

    // Dropped on a tab: an app moves there from the group shown, a
    // category tile into it - not where it is already, not into Lost &
    // Found, not a category into itself or one inside it; only while the
    // grid shows the menu's groups and the menu is arranged here.
    function test_aDropOnATab() {
        const editing = make()
        verify(editing.canDrop("Office", ["chess"], ""))
        verify(!editing.canDrop("Games", ["chess"], ""), "where it is shown")
        verify(!editing.canDrop("Lost", ["chess"], ""), "Lost & Found takes no app")
        verify(!editing.canDrop("Other", ["chess"], ""), "no group of the menu")
        verify(!editing.canDrop("Office", [], ""), "nothing dragged")
        verify(editing.canDrop("Office", [], "Games/Arcade/"))
        verify(!editing.canDrop("Games", [], "Games/Arcade/"), "where it is already")
        verify(!editing.canDrop("Games", [], "Games/"), "into itself")
        verify(editing.drop("Office", ["chess", "pac"], ""))
        verify(editing.drop("Office", [], "Games/Arcade/"))
        verify(!editing.drop("Games", ["chess"], ""))
        compare(treeStub.calls, ["apps chess,pac Games/ Office/", "move Games/Arcade/ Office/"])
        editing.menuGroupsShown = false
        verify(!editing.canDrop("Office", ["chess"], ""), "the groups not shown: from where unknown")
        editing.menuGroupsShown = true
        treeStub.editable = false
        verify(!editing.canDrop("Office", ["chess"], ""), "not arranged here")
    }
}
