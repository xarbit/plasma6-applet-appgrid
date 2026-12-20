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
        function placesOf(sid) {
            return { chess: ["Games/"], pac: ["Games/"], board: ["Games/Board/"], arcade: ["Games/Arcade/", "Office/"],
                     kate: ["Office/"], snake: ["Games/Arcade/"] }[sid] || []
        }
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
    // Where an app's menu edits start: the group open, while the menu's
    // groups are shown; else the category it is in under where it is
    // shown - a section's path, or the flat grid's tab ("" for All). In
    // several there, or a selection across them: none (added, not moved).
    // Nowhere of the menu's (favourites): no edits.
    function test_whereAnAppsEditsStart() {
        const editing = make({ menuGroupsShown: false, flatScope: "" })
        const origin = (sids, scope) => editing.originOf(sids, scope)
        compare(origin(["board"]), { edits: true, from: "Games/Board/" }, "All: its one category")
        compare(origin(["arcade"]), { edits: true, from: null }, "All: in two")
        compare(origin(["arcade"], "Office/"), { edits: true, from: "Office/" }, "a tab: the one under it")
        compare(origin(["arcade"], "Games/"), { edits: true, from: "Games/Arcade/" }, "a section: deeper is under it")
        compare(origin(["arcade", "snake"], "Games/"), { edits: true, from: "Games/Arcade/" }, "a selection all in one")
        compare(origin(["board", "snake"], "Games/"), { edits: true, from: null }, "a selection across two")
        compare(origin(["kate"], "Games/"), { edits: true, from: null }, "none under the tab")
        compare(origin(["board"], null), { edits: false, from: null }, "nowhere of the menu's")
        editing.flatScope = null
        compare(origin(["board"]), { edits: false, from: null }, "the flat grid's: none")
        editing.menuGroupsShown = true
        compare(origin(["board"], ""), { edits: false, from: null }, "groups shown: not in the one open")
        compare(origin(["chess"], ""), { edits: true, from: "Games/" })
        treeStub.editable = false
        compare(origin(["chess"], ""), { edits: false, from: null }, "not arranged here")
    }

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
        // The groups not shown: from where it is under the flat grid's
        // scope, or the one its view gave (a section's).
        editing.flatScope = ""
        verify(editing.canDrop("Office", ["board"], ""), "All: its one category")
        verify(!editing.canDrop("Office", ["arcade"], ""), "All: in two - out of which?")
        verify(editing.canDrop("Help", ["arcade"], "", "Games/"), "a section's: the one under it")
        verify(!editing.canDrop("Office", ["kate"], "", "Office/"), "where it is")
        verify(!editing.canDrop("Office", [], "Games/Arcade/"), "a category tile only where groups are shown")
        treeStub.calls = []
        verify(editing.drop("Help", ["arcade"], "", "Games/"))
        compare(treeStub.calls, ["apps arcade Games/Arcade/ Help/"])
        editing.flatScope = null
        verify(!editing.canDrop("Office", ["board"], ""), "the favourites: none of the menu's")
        editing.menuGroupsShown = true
        treeStub.editable = false
        verify(!editing.canDrop("Office", ["chess"], ""), "not arranged here")
    }
}
