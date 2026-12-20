/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Coverage for PanelMenus.qml: it loads from plain stubs, a search
    result's menu asks the runner about the runner's own row, not the
    unified search row, and the category and menu folder menus edit the
    right path.
*/

import QtQuick
import QtTest

import "../../package/contents/ui/controllers"
import "../../package/contents/ui/views"

TestCase {
    id: testCase
    name: "PanelMenus"
    width: 400
    height: 400
    when: windowShown

    property var favoriteIdRows: []
    property var actionRows: []
    property var editedPaths: []

    QtObject {
        id: cfgStub
        property bool favoriteFoldersEnabled: false
        property bool enableActivities: false
    }

    QtObject {
        id: searchStub
        function get(index) { return index === 7 ? ({ sourceIndex: 2 }) : null }
        function runnerActions(index) { testCase.actionRows.push(index); return [] }
    }

    Component {
        id: menusComponent
        PanelMenus {
            cfg: cfgStub
            searchModel: searchStub
            launcherActions: ({
                pinToTaskManager: df => {}, addToDesktop: df => {},
                canPinToTaskManager: () => false, canAddToDesktop: () => false,
                editMenuItem: path => testCase.editedPaths.push(path)
            })
            plasmoidBridge: ({
                menuTreeModel: null,
                launchService: ({ appActions: sid => [], launchAction: (sid, name) => {}, isFile: sid => false, openWithFor: sid => [] }),
                systemActions: ({ canManageInDiscover: sid => false, openInDiscover: sid => {} }),
                runner: ({
                    favoriteId: function(row) { testCase.favoriteIdRows.push(row); return "" },
                    runAction: (row, action) => false
                })
            })
        }
    }

    function test_runnerResultUsesTheRunnerRow() {
        favoriteIdRows = []
        actionRows = []
        var menus = createTemporaryObject(menusComponent, testCase)
        verify(menus)
        menus.showForRunnerResult(7)
        compare(favoriteIdRows.join(","), "2", "the runner's row")
        compare(actionRows.join(","), "7", "actions by the unified row")
        menus.showForRunnerResult(3)
        compare(favoriteIdRows.length, 1, "no menu for a row that isn't there")
        menus.close()
    }

    // A category tab's and a menu folder's menu: what they open for, and the
    // path the menu editor opens at.
    function test_categoryAndMenuFolderMenus() {
        editedPaths = []
        var menus = createTemporaryObject(menusComponent, testCase,
                                          { appsModel: { categoryMenuPath: key => "/" + key + "/",
                                                         categoryName: key => key === "Games" ? "Spiele" : key } })
        menus.showForCategory("Games")
        compare(menus._menuContext.kind, "category")
        compare(menus._menuContext.key, "Games")
        const menuMenu = findChild(menus, "menuMenu")
        verify(menuMenu)
        verify(menuMenu.entries[0].text.indexOf("Spiele") >= 0, "the menu names the category: " + menuMenu.entries[0].text)
        menus._runMenu("editCategory")
        menus._runMenu("editMenu")
        menus.showForMenuFolder("Office/")
        compare(menus._menuContext.kind, "menuFolder")
        compare(menus._menuContext.appIds.length, 0)
        menus._runMenu("editMenu")
        compare(editedPaths.join(","), "/Games/,,Office/")
        menus.close()
    }

    // Over the grid, the menus leave the cells their hover and their
    // clicks, and keep where a right click was (#209).
    Window {
        id: win
        width: 200
        height: 200
        visible: true
        MouseArea {
            id: cellStub
            anchors.fill: parent
            hoverEnabled: true
            acceptedButtons: Qt.LeftButton | Qt.RightButton
            property int clicks: 0
            onClicked: clicks++
        }
    }

    function test_cellsKeepHoverAndClicks() {
        var menus = createTemporaryObject(menusComponent, win.contentItem, { "anchors.fill": win.contentItem })
        tryVerify(() => win.visible)
        waitForRendering(win.contentItem)
        mouseMove(cellStub, 50, 50, -1, Qt.NoButton)
        mouseMove(cellStub, 60, 60, -1, Qt.NoButton)
        tryVerify(() => cellStub.containsMouse, 1000, "the cell still hovers")
        mouseClick(cellStub, 80, 90, Qt.RightButton)
        compare(cellStub.clicks, 1, "the cell still gets the click")
        compare(menus._pointer, Qt.point(80, 90), "where the menu opens")
    }

    // An app's menu knows the menu group it was opened in only on the
    // menu's groups shown and editable, the app in the group shown - not
    // from the recents row, nor elsewhere (docs/menu-editing.md).
    QtObject {
        id: treeStub
        property bool editable: true
        property string currentPath: "Games/"
        property var calls: []
        function groups() { return [{ path: "Games/", name: "Spiele", icon: "games", depth: 1, takesApps: true }] }
        function placesOf(sid) { return sid === "chess" ? ["Games/"] : ["Office/"] }
        function folderAppIds(path) { return ["chess"] }
        function isOwnGroup(path) { return false }
        function canDeleteGroup(path) { return path !== "Other/" }
        function appCount(path) { return 30 }
        function editGroup(path, name, icon) { calls.push("edit " + path + " " + name + " " + icon) }
        function sortGroup(path) { calls.push("sort " + path) }
        function restoreGroup(path) { calls.push("restore " + path) }
        function deleteGroup(path) { calls.push("delete " + path) }
        function moveGroup(path, into) { calls.push("move " + path + " " + into) }
        function placeGroup(path, before) { calls.push("place " + path + " " + before); return true }
        function createGroup(parent, name, sids, icon) { calls.push("create " + parent + " " + name + " " + sids.length + " " + icon) }
    }
    // The dialogs, answering at once: what they were asked is kept.
    QtObject {
        id: dialogsStub
        property var asked: []
        function askName(title, current, onName) { asked.push("name " + title + " [" + current + "]"); onName("Neu") }
        function confirm(title, subtitle, onYes) { asked.push("confirm " + title + " | " + subtitle); onYes() }
        function editGroup(title, name, icon, iconsOf, onDone) { asked.push(title + " [" + name + "] [" + icon + "] " + iconsOf(6)); onDone("Neu", "joystick") }
    }
    function bridgeWith(tree) {
        return { menuTreeModel: tree,
                 launchService: ({ appActions: sid => [], launchAction: (sid, name) => {}, isFile: sid => false, openWithFor: sid => [] }),
                 systemActions: ({ canManageInDiscover: sid => false, openInDiscover: sid => {} }),
                 runner: ({ favoriteId: row => "", runAction: (row, action) => false }),
                 themeIconNames: context => ["kind" + context] }
    }

    // A group of the menu, arranged in AppGrid: its edits, through the
    // dialogs; the empty space makes a group where it is shown.
    function test_aMenuGroupsEdits() {
        treeStub.calls = []
        dialogsStub.asked = []
        var menus = createTemporaryObject(menusComponent, testCase, { plasmoidBridge: bridgeWith(treeStub), launcherDialogs: dialogsStub })
        const menuMenu = findChild(menus, "menuMenu")
        menus.showForMenuFolder("Games")
        verify(menuMenu.entries.some(r => r.id === "editGroup"), "editable: the edits are there")
        verify(menuMenu.entries.some(r => r.id === "deleteGroup"))
        menus.showForMenuFolder("Other")
        verify(!menuMenu.entries.some(r => r.id === "deleteGroup"), "Lost & Found: no delete")
        menus.showForMenuFolder("Games")
        menus._runMenuWith("editGroup", null)
        menus._runMenuWith("sortGroup", null)
        menus._runMenuWith("moveGroup", "Office/")
        menus._runMenuWith("restoreGroup", null)
        menus._runMenuWith("deleteGroup", null)
        compare(treeStub.calls, ["edit Games Neu joystick", "sort Games", "move Games Office/", "restore Games", "delete Games"])
        compare(dialogsStub.asked[0], "Edit Category [Spiele] [games] kind6", "its name, its icon, the theme's icons by kind")
        verify(dialogsStub.asked[2].indexOf("Delete \"Spiele\"?") === 8, dialogsStub.asked[2])
        verify(dialogsStub.asked[2].indexOf("30 apps") >= 0, dialogsStub.asked[2])
        menus.close()
        treeStub.calls = []
        menus.showForMenuEmptyArea()
        compare(menuMenu.entries.map(r => r.id), ["newGroup"])
        menus._runMenuWith("newGroup", null)
        compare(treeStub.calls, ["create Games/ Neu 0 joystick"], "a name and an icon")
        compare(dialogsStub.asked[dialogsStub.asked.length - 1], "New Category [] [] kind6")
        menus.close()
    }

    Component {
        id: editingComponent
        CategoryEditing {}
    }
    function editingWith(apps) {
        return createTemporaryObject(editingComponent, testCase, { appsModel: apps, menuTree: treeStub })
    }

    // A tab, arranged in AppGrid: a category's edits, and Move Left / Move
    // Right along the bar - beside its neighbours there; none past an end.
    function test_aTabsEdits() {
        treeStub.calls = []
        dialogsStub.asked = []
        const apps = { categoryMenuPath: key => key + "/", categoryName: key => key }
        var menus = createTemporaryObject(menusComponent, testCase,
                                          { plasmoidBridge: bridgeWith(treeStub), launcherDialogs: dialogsStub,
                                            appsModel: apps, categoryEditing: editingWith(apps) })
        const menuMenu = findChild(menus, "menuMenu")
        const tabs = ["Office", "Games", "Help"]
        menus.showForCategory("Games", tabs)
        const ids = menuMenu.entries.map(r => r.id)
        verify(ids.indexOf("editGroup") >= 0 && ids.indexOf("editCategory") >= 0, ids)
        verify(menuMenu.entries.find(r => r.id === "moveLeft").enabled)
        verify(menuMenu.entries.find(r => r.id === "moveRight").enabled)
        menus._runMenuWith("moveLeft", null)
        menus._runMenuWith("moveRight", null)
        menus._runMenuWith("editGroup", null)
        menus._runMenuWith("moveGroup", "Office/")
        compare(treeStub.calls, ["place Games/ Office/", "place Help/ Games/", "edit Games/ Neu joystick", "move Games/ Office/"])
        menus.showForCategory("Office", tabs)
        verify(!menuMenu.entries.find(r => r.id === "moveLeft").enabled, "the first: not left")
        menus.showForCategory("Help", tabs)
        verify(!menuMenu.entries.find(r => r.id === "moveRight").enabled, "the last: not right")
        menus.close()
    }

    // Where an app's menu edits start: the group open, while the menu's
    // groups are shown; else the category it is in under where it is
    // shown - a section's path, or the flat grid's tab ("" for All). In
    // several there, or a selection across them: none (added, not moved).
    // Nowhere of the menu's (favourites, recents): no edits.
    QtObject {
        id: placesTree
        property bool editable: true
        property string currentPath: "Games/"
        function placesOf(sid) {
            return { chess: ["Games/Board/"], pac: ["Games/Arcade/", "Office/"], kate: ["Office/"], snake: ["Games/Arcade/"] }[sid] || []
        }
        function groups() { return [] }
    }
    function test_whereAnAppsEditsStart() {
        var menus = createTemporaryObject(menusComponent, testCase, { plasmoidBridge: bridgeWith(placesTree) })
        const origin = (sids, scope) => menus._menuOrigin(sids, scope)
        compare(origin(["chess"], ""), { edits: true, from: "Games/Board/" }, "All: its one category")
        compare(origin(["pac"], ""), { edits: true, from: null }, "All: in two")
        compare(origin(["pac"], "Office/"), { edits: true, from: "Office/" }, "a tab: the one under it")
        compare(origin(["pac"], "Games/"), { edits: true, from: "Games/Arcade/" }, "a section: deeper is under it")
        compare(origin(["pac", "snake"], "Games/"), { edits: true, from: "Games/Arcade/" }, "a selection all in one")
        compare(origin(["chess", "snake"], "Games/"), { edits: true, from: null }, "a selection across two")
        compare(origin(["kate"], "Games/"), { edits: true, from: null }, "none under the tab")
        compare(origin(["chess"], null), { edits: false, from: null }, "nowhere of the menu's")
        menus.menuGroupsShown = true
        compare(origin(["chess"], ""), { edits: false, from: null }, "groups shown: not in the one open")
        placesTree.currentPath = "Games/Board/"
        compare(origin(["chess"], ""), { edits: true, from: "Games/Board/" })
        placesTree.currentPath = "Games/"
        menus.menuGroupsShown = false
        placesTree.editable = false
        compare(origin(["chess"], ""), { edits: false, from: null }, "not arranged here")
        placesTree.editable = true
        // The flat grid's scope when none is given; recents: none.
        menus.flatScope = "Office/"
        const appMenu = findChild(menus, "appMenu")
        menus.showForApp("pac", "", [])
        compare(appMenu.menuFrom, "Office/")
        verify(appMenu.menuEdits)
        menus.showForApp("pac", "", [], true, false, "Games/")
        compare(appMenu.menuFrom, "Games/Arcade/", "a section's scope wins")
        menus.showForApp("pac", "", [], true, true)
        verify(!appMenu.menuEdits, "the recents row")
        menus.close()
    }

    // Not arranged in AppGrid: the menu as it was, no empty-space menu.
    function test_noEditsWhenNotArranged() {
        treeStub.editable = false
        const apps = { categoryMenuPath: key => key + "/", categoryName: key => key }
        var menus = createTemporaryObject(menusComponent, testCase, { plasmoidBridge: bridgeWith(treeStub), launcherDialogs: dialogsStub,
                                          appsModel: apps, categoryEditing: editingWith(apps) })
        const menuMenu = findChild(menus, "menuMenu")
        menus.showForMenuFolder("Games")
        compare(menuMenu.entries.map(r => r.type === "separator" ? "---" : r.id), ["openFolder", "launchAll", "editMenu"])
        menus.showForCategory("Games", ["Games"])
        compare(menuMenu.entries.map(r => r.id), ["editCategory", "editMenu"], "a tab: the menu editor only")
        menus.close()
        menus.showForMenuEmptyArea()
        verify(!menuMenu.opened)
        treeStub.editable = true
    }
    function test_anAppsMenuGroup() {
        const tree = treeStub
        tree.editable = true
        const bridge = { menuTreeModel: tree,
                         launchService: ({ appActions: sid => [], launchAction: (sid, name) => {}, isFile: sid => false, openWithFor: sid => [] }),
                         systemActions: ({ canManageInDiscover: sid => false, openInDiscover: sid => {} }),
                         runner: ({ favoriteId: row => "", runAction: (row, action) => false }) }
        var menus = createTemporaryObject(menusComponent, testCase, { plasmoidBridge: bridge, menuGroupsShown: true })
        const appMenu = findChild(menus, "appMenu")
        verify(appMenu)
        menus.showForApp("chess", "", [])
        compare(appMenu.menuFrom, "Games/")
        menus.close()
        menus.showForApp("writer", "", [])
        compare(appMenu.menuFrom, null, "not in the group shown")
        menus.close()
        menus.showForApp("chess", "", [], true, true)
        compare(appMenu.menuFrom, null, "from the recents row")
        menus.close()
        menus.menuGroupsShown = false
        menus.showForApp("chess", "", [])
        compare(appMenu.menuFrom, null, "another grid shown")
        menus.close()
        tree.editable = false
        menus.menuGroupsShown = true
        menus.showForApp("chess", "", [])
        compare(appMenu.menuFrom, null, "not arranged")
        menus.close()
        tree.editable = true
    }
}
