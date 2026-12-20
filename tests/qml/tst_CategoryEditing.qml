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
                     kate: ["Office/"], snake: ["Games/Arcade/"], deep: ["Games/Board/Chess/"],
                     twice: ["Games/Arcade/", "Games/Board/"] }[sid] || []
        }
        property var calls: []
        function acceptsApps(path) { return path !== "Lost/" }
        function moveApps(sids, from, to) { calls.push("apps " + sids.join(",") + " " + from + " " + to); return true }
        function copyApps(sids, to) { calls.push("add " + sids.join(",") + " " + to); return true }
        function placeApps(path, order) { calls.push("order " + path + " " + order.join(",")); return true }
        function putApps(sids, from, to, order, copy) { calls.push((copy ? "put+ " : "put ") + sids.join(",") + " " + from + ">" + to + " " + order.join(",")); return true }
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
        const origin = (sids, scope) => {
            const o = editing.originOf(sids, scope)
            return { edits: o.edits, from: o.from }
        }
        // Where it looked: the scope given, else the flat grid's; none for
        // the group open.
        compare(editing.originOf(["board"], "Games/").scope, "Games/")
        compare(editing.originOf(["board"]).scope, "")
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
        compare(editing.originOf(["chess"], "").scope, null, "the group open")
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

    // Dropped on a tab: an app moves there from where it is shown - or is
    // added: with Ctrl, or where it is in several there; not where it is
    // already, not into Lost & Found. A category tile moves into it, while
    // the groups are shown - not into itself or one inside it.
    function test_aDropOnATab() {
        const editing = make()
        const act = (key, sids, folderId, scope, copy) => editing.dropAction(key, sids, folderId || "", scope, !!copy)
        compare(act("Office", ["chess"]), "move")
        compare(act("Office", ["chess"], "", undefined, true), "add", "Ctrl: added")
        compare(act("Games", ["chess"]), "", "where it is shown")
        compare(act("Games", ["chess"], "", undefined, true), "", "added where it is already")
        compare(act("Lost", ["chess"]), "", "Lost & Found takes no app")
        compare(act("Other", ["chess"]), "", "no group of the menu")
        compare(act("Office", []), "", "nothing dragged")
        compare(act("Office", [], "Games/Arcade/"), "move")
        compare(act("Games", [], "Games/Arcade/"), "", "where it is already")
        compare(act("Games", [], "Games/"), "", "into itself")
        verify(editing.drop("Office", ["chess", "pac"], "", undefined, false))
        verify(editing.drop("Office", [], "Games/Arcade/", undefined, false))
        verify(editing.drop("Help", ["chess"], "", undefined, true))
        verify(!editing.drop("Games", ["chess"], "", undefined, false))
        compare(treeStub.calls, ["apps chess,pac Games/ Office/", "move Games/Arcade/ Office/", "add chess Help/"])
        // The groups not shown: from where it is under the flat grid's
        // scope, or the one its view gave (a section's).
        editing.menuGroupsShown = false
        editing.flatScope = ""
        compare(act("Office", ["board"]), "move", "All: its one category")
        compare(act("Help", ["arcade"]), "add", "All: in two - added, out of which?")
        compare(act("Office", ["arcade"]), "", "in two, one of them Office: there already")
        compare(act("Help", ["arcade"], "", "Games/"), "move", "a section's: the one under it")
        compare(act("Office", ["kate"], "", "Office/"), "", "where it is")
        compare(act("Office", [], "Games/Arcade/"), "", "a category tile only where groups are shown")
        treeStub.calls = []
        verify(editing.drop("Help", ["arcade"], "", "Games/", false))
        verify(editing.drop("Help", ["arcade"], "", undefined, false))
        compare(treeStub.calls, ["apps arcade Games/Arcade/ Help/", "add arcade Help/"])
        editing.flatScope = null
        compare(act("Office", ["board"]), "", "the favourites: none of the menu's")
        editing.menuGroupsShown = true
        treeStub.editable = false
        compare(act("Office", ["chess"]), "", "not arranged here")
    }

    // An app dragged along the sections and let go: within its group, the
    // order; into another, moved there (added with Ctrl, or where it is in
    // several) and put in its place; one folded into the sub-section it is
    // shown in has no order there; nothing moved, nothing made.
    function test_aSectionDrop() {
        const editing = make({ menuGroupsShown: false })
        const drop = (sid, from, to, copy) => editing.sectionDrop({ storageId: sid, fromCategory: from[0], fromFolder: from[1],
                                                                   toCategory: to[0], toFolder: to[1], order: [sid, "x"], moved: true }, !!copy)
        verify(drop("chess", ["Games", ""], ["Games", ""]))
        verify(drop("board", ["Games", "Games/Board/"], ["Office", ""]))
        verify(drop("board", ["Games", "Games/Board/"], ["Office", ""], true))
        verify(drop("arcade", ["Games", ""], ["Help", ""]), "under Games in one: moved from it")
        verify(drop("twice", ["Games", ""], ["Help", ""]), "in two under Games: added")
        compare(treeStub.calls, ["order Games/ chess,x",
                                 "put board Games/Board/>Office/ board,x",
                                 "put+ board Games/Board/>Office/ board,x",
                                 "put arcade Games/Arcade/>Help/ arcade,x",
                                 "put+ twice >Help/ twice,x"])
        treeStub.calls = []
        verify(!drop("deep", ["Games", "Games/Board/"], ["Games", "Games/Board/"]), "folded into the sub-section: no order there")
        verify(!drop("chess", ["Games", ""], ["Lost", ""]), "Lost & Found takes no app")
        verify(!editing.sectionDrop({ storageId: "chess", fromCategory: "Games", fromFolder: "", toCategory: "Office", toFolder: "", order: [], moved: false }, false),
               "nothing moved")
        compare(treeStub.calls, [])
        treeStub.editable = false
        verify(!drop("chess", ["Games", ""], ["Office", ""]), "not arranged here")
    }
}
