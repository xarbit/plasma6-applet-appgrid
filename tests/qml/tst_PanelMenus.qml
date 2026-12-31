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
                launchService: ({ appActions: sid => [], launchAction: (sid, name) => {}, isFile: sid => false, isAppFile: sid => false, openWithFor: sid => [] }),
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
        property string groupName: "Spiele"
        function groups() { return [{ path: "Games/", name: groupName, icon: "games", depth: 1, takesApps: true }] }
        function placesOf(sid) { return sid === "chess" ? ["Games/"] : ["Office/"] }
        function folderAppIds(path) { return ["chess"] }
        function isOwnGroup(path) { return false }
        function canDeleteGroup(path) { return path !== "Other/" }
        function isChangedGroup(path) { return true }
        property bool ownOrder: true
        function hasOwnOrder(path) { return ownOrder }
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
        function confirm(title, subtitle, onYes, actionText, actionIcon) { asked.push("confirm " + title + " | " + subtitle + " [" + actionText + "]"); onYes() }
        function editGroup(title, name, icon, iconsOf, onDone, note) { asked.push(title + " [" + name + "] [" + icon + "] " + iconsOf(6) + (note ? " | " + note : "")); onDone("Neu", "joystick") }
    }
    function bridgeWith(tree) {
        return { menuTreeModel: tree,
                 launchService: ({ appActions: sid => [], launchAction: (sid, name) => {}, isFile: sid => false, isAppFile: sid => false, openWithFor: sid => [] }),
                 systemActions: ({ canManageInDiscover: sid => false, openInDiscover: sid => {} }),
                 runner: ({ favoriteId: row => "", runAction: (row, action) => false }),
                 themeIconNames: context => ["kind" + context] }
    }

    // A group of the menu, arranged in AppGrid: its edits, through the
    // dialogs; the empty space makes a group where it is shown.
    // A category's name comes from a .directory file anyone can write: in a
    // dialog's heading it is text, never markup (review 2026-12-27, F21-DS).
    function test_aCategoryNameInAHeadingIsNoMarkup() {
        dialogsStub.asked = []
        treeStub.groupName = "<b>Spiele</b>"
        var menus = createTemporaryObject(menusComponent, testCase, { plasmoidBridge: bridgeWith(treeStub), launcherDialogs: dialogsStub })
        menus.showForMenuFolder("Games")
        menus._runMenuWith("sortGroup", null)
        treeStub.groupName = "Spiele"
        const heading = dialogsStub.asked[0]
        verify(heading.indexOf("<b>") < 0, "no tag Qt would read: " + heading)
        verify(heading.indexOf("<\u2060b>Spiele<\u2060/b>") >= 0, "the name as typed: " + heading)
    }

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
        // A section's or tile's new category: inside it (U1).
        treeStub.calls = []
        menus._runMenuWith("newGroup", menuMenu.entries.find(r => r.id === "newGroup").arg)
        compare(treeStub.calls, ["create Games/ Neu 0 joystick"])
        treeStub.calls = []
        compare(dialogsStub.asked[0], "Edit Category “Spiele” [Spiele] [games] kind6 | A new name replaces the category's translated names in every language.",
                "named; its name, its icon, the theme's icons by kind; a system one's translations go with a new name")
        // Named for what they do, not OK (U4); Sort asks as an order set by
        // hand would go (U3).
        verify(dialogsStub.asked[1].startsWith("confirm Sort “Spiele” A–Z?"), dialogsStub.asked[1])
        verify(dialogsStub.asked[1].endsWith("[Sort A–Z]"), dialogsStub.asked[1])
        verify(dialogsStub.asked[2].endsWith("[Restore Default]"), dialogsStub.asked[2])
        verify(dialogsStub.asked[3].startsWith("confirm Delete “Spiele”?"), dialogsStub.asked[3])
        verify(dialogsStub.asked[3].indexOf("30 apps") >= 0, dialogsStub.asked[3])
        verify(dialogsStub.asked[3].endsWith("[Delete Category]"), dialogsStub.asked[3])
        // No order of its own: nothing to lose, so no question.
        treeStub.ownOrder = false
        treeStub.calls = []
        const before = dialogsStub.asked.length
        menus._runMenuWith("sortGroup", null)
        compare(treeStub.calls, ["sort Games"])
        compare(dialogsStub.asked.length, before)
        treeStub.ownOrder = true
        menus.close()
        treeStub.calls = []
        menus.showForMenuEmptyArea()
        compare(menuMenu.entries.map(r => r.id), ["newGroup"])
        menus._runMenuWith("newGroup", null)
        compare(treeStub.calls, ["create Games/ Neu 0 joystick"], "a name and an icon")
        compare(dialogsStub.asked[dialogsStub.asked.length - 1], "New Category [] [] kind6")
        menus.close()
        // The flat grid's empty space, no favourites' group to make there:
        // a category on the top level, wherever the tree stands (U1).
        treeStub.calls = []
        menus.showForEmptyArea()
        compare(menuMenu.entries.map(r => r.id), ["newGroup"])
        menus._runMenuWith("newGroup", null)
        compare(treeStub.calls, ["create  Neu 0 joystick"])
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
        verify(ids.indexOf("editGroup") >= 0 && ids.indexOf("editCategory") < 0 && ids.indexOf("editMenu") >= 0, ids)
        verify(menuMenu.entries.find(r => r.id === "moveLeft").enabled)
        verify(menuMenu.entries.find(r => r.id === "moveRight").enabled)
        menus._runMenuWith("moveLeft", null)
        menus._runMenuWith("moveRight", null)
        menus._runMenuWith("editGroup", null)
        menus._runMenuWith("moveGroup", "Office/")
        compare(treeStub.calls, ["place Games/ Office/", "place Help/ Games/", "edit Games/ Neu joystick", "move Games/ Office/"])
        // A tab's new category: one more on the bar (U1).
        treeStub.calls = []
        const tabNew = menuMenu.entries.find(r => r.id === "newGroup")
        menus._runMenuWith("newGroup", tabNew.arg)
        compare(treeStub.calls, ["create  Neu 0 joystick"])
        menus.showForCategory("Office", tabs)
        verify(!menuMenu.entries.find(r => r.id === "moveLeft").enabled, "the first: not left")
        menus.showForCategory("Help", tabs)
        verify(!menuMenu.entries.find(r => r.id === "moveRight").enabled, "the last: not right")
        // Right to left: the first tab is on the right - it moves left, and
        // Move Left takes it later in the order (U8).
        menus.mirrored = true
        menus.showForCategory("Office", tabs)
        verify(menuMenu.entries.find(r => r.id === "moveLeft").enabled, "mirrored: the first can go left")
        verify(!menuMenu.entries.find(r => r.id === "moveRight").enabled, "mirrored: the first, not right")
        treeStub.calls = []
        menus._runMenuWith("moveLeft", null)
        compare(treeStub.calls, ["place Games/ Office/"], "Office after Games: Games before it")
        menus.close()
    }

    // An app's menu edits start where CategoryEditing says (its tests),
    // from the flat grid's scope unless the view gives one; the recents row
    // and a host without it have none.
    QtObject {
        id: placesTree
        property bool editable: true
        property string currentPath: "Games/"
        function placesOf(sid) { return sid === "pac" ? ["Games/Arcade/", "Office/"] : [] }
        function groups() { return [] }
    }
    function test_anAppsMenuEditsStartWhereShown() {
        const editing = createTemporaryObject(editingComponent, testCase, { menuTree: placesTree, flatScope: "Office/" })
        var menus = createTemporaryObject(menusComponent, testCase, { plasmoidBridge: bridgeWith(placesTree), categoryEditing: editing })
        const appMenu = findChild(menus, "appMenu")
        menus.showForApp("pac", "", [])
        compare(appMenu.menuFrom, "Office/")
        verify(appMenu.menuEdits)
        menus.showForApp("pac", "", [], true, false, "Games/")
        compare(appMenu.menuFrom, "Games/Arcade/", "a section's scope wins")
        compare(appMenu.menuScope, "Games/", "and where it looked")
        menus.showForApp("pac", "", [], true, true)
        verify(!appMenu.menuEdits, "the recents row")
        menus.categoryEditing = null
        menus.showForApp("pac", "", [])
        verify(!appMenu.menuEdits, "no edits without it")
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
                         launchService: ({ appActions: sid => [], launchAction: (sid, name) => {}, isFile: sid => false, isAppFile: sid => false, openWithFor: sid => [] }),
                         systemActions: ({ canManageInDiscover: sid => false, openInDiscover: sid => {} }),
                         runner: ({ favoriteId: row => "", runAction: (row, action) => false }) }
        const editing = createTemporaryObject(editingComponent, testCase, { menuTree: tree, menuGroupsShown: true })
        var menus = createTemporaryObject(menusComponent, testCase, { plasmoidBridge: bridge, categoryEditing: editing })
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
        editing.menuGroupsShown = false
        menus.showForApp("chess", "", [])
        compare(appMenu.menuFrom, null, "another grid shown")
        menus.close()
        tree.editable = false
        editing.menuGroupsShown = true
        menus.showForApp("chess", "", [])
        compare(appMenu.menuFrom, null, "not arranged")
        menus.close()
        tree.editable = true
    }
}
