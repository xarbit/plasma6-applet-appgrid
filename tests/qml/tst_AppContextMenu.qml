/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Coverage for AppContextMenu.qml: what the menu reads about the app when it
    opens. "Remove from Folder" follows the app's folder each time, not the
    folder it was in when the menu last opened on it.
*/

import QtQuick
import QtTest

import "../../package/contents/ui/widgets"

TestCase {
    id: testCase
    name: "AppContextMenu"
    width: 400
    height: 400
    when: windowShown

    // sid -> folder id, read by the grouped-model stub.
    property var folderOf: ({})

    QtObject {
        id: groupedStub
        property bool editable: true
        property bool canGoBack: false
        property var favoriteFolders: []
        function folderOfMember(sid) { return testCase.folderOf[sid] || "" }
        function folderMembers(folderId) { return [] }
    }
    QtObject {
        id: managerStub
        property var sharedFavoritesModel: null
        property var favoritesGroupedModel: groupedStub
        property var favouriteSids: []
        function isFavorite(sid) { return favouriteSids.indexOf(sid) >= 0 }
    }

    Component {
        id: menuComponent
        AppContextMenu {
            favoritesManager: managerStub
            foldersEnabled: true
            launcherActions: ({
                pinToTaskManager: df => {}, addToDesktop: df => {}, editMenuItem: sid => {},
                canPinToTaskManager: () => false, canAddToDesktop: () => false
            })
            launchService: ({ appActions: sid => [], launchAction: (sid, name) => {} })
            systemActions: ({ canManageInDiscover: sid => false, openInDiscover: sid => {} })
            runner: ({ runAction: (row, action) => false })
        }
    }

    function test_removeFromFolderFollowsTheFolderOnOpen() {
        var menu = createTemporaryObject(menuComponent, testCase)
        verify(menu)
        testCase.folderOf = { a: "f1" }
        menu.showForApp("a", "", [])
        verify(menu.popupInFolder, "in a folder")
        menu.close()
        // The same app again, after it left the folder: past the reopen guard.
        wait(300)
        testCase.folderOf = {}
        menu.showForApp("a", "", [])
        verify(!menu.popupInFolder, "no longer in a folder")
        menu.close()
    }

    // Right-clicking a selected app among several opens the selection menu,
    // counting which of them are favourites.
    function test_selectionCountsFavourites() {
        var menu = createTemporaryObject(menuComponent, testCase)
        managerStub.favouriteSids = ["b"]
        menu.showForApp("a", "", ["a", "b", "c"])
        verify(menu.isMultiSelect)
        compare(menu.popupFavCount, 1)
        compare(menu.popupNonFavCount, 2)
        compare(menu.popupActions.length, 0, "no jump-list actions for a selection")
        menu.close()
        managerStub.favouriteSids = []
    }

    function test_noFolderRowWithFoldersOff() {
        var menu = createTemporaryObject(menuComponent, testCase, { foldersEnabled: false })
        testCase.folderOf = { a: "f1" }
        menu.showForApp("a", "", [])
        verify(!menu.popupInFolder)
        menu.close()
    }

    // The single-app menu lists its entries in the declared order, with the
    // conditional ones (jump list, Remove from Folder, Add to Selection and
    // its separator, Manage in Discover) in their places.
    Component {
        id: fullMenuComponent
        AppContextMenu {
            favoritesManager: managerStub
            foldersEnabled: true
            launcherActions: ({
                pinToTaskManager: df => {}, addToDesktop: df => {}, editMenuItem: sid => {},
                canPinToTaskManager: () => true, canAddToDesktop: () => true
            })
            launchService: ({
                appActions: sid => sid === "j" ? [{ name: "new", text: "New Window", icon: "" }] : [],
                launchAction: (sid, name) => {}
            })
            systemActions: ({ canManageInDiscover: sid => true, openInDiscover: sid => {} })
            runner: ({ runAction: (row, action) => false })
        }
    }

    function menuLabels(menu) {
        for (let i = 0; i < menu.data.length; ++i) {
            const m = menu.data[i]
            if (m.itemAt === undefined)
                continue
            const out = []
            for (let k = 0; k < m.count; ++k) {
                const it = m.itemAt(k)
                out.push(it.text !== undefined && it.text !== "" ? it.text : "---")
            }
            if (out.indexOf("Hide Application") >= 0)
                return out.join(" | ")
        }
        return ""
    }

    function test_singleMenuOrder() {
        var menu = createTemporaryObject(fullMenuComponent, testCase)
        const tail = "Pin to Task Manager | Add to Desktop | Edit Application"
            + " | Manage in Discover… | --- | Hide Application"
        const cases = [
            ["a", {}, "Add to Favorites | Add to Selection | --- | " + tail],
            ["j", { j: "f1" }, "New Window | Add to Favorites | Remove from Folder | Add to Selection | --- | " + tail],
            ["a", {}, "Add to Favorites | Add to Selection | --- | " + tail],
        ]
        for (const [sid, folders, expected] of cases) {
            testCase.folderOf = folders
            menu.showForApp(sid, "/x/" + sid + ".desktop", [])
            // Submenus (Add to Folder, Show in Favorites) follow; not checked here.
            tryVerify(() => menuLabels(menu).startsWith(expected), 1000, sid + ": " + menuLabels(menu))
            menu.close()
            wait(300) // past the reopen guard
        }
        testCase.folderOf = {}
    }
}
