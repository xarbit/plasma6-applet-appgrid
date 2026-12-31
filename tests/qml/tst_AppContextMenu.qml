/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Coverage for AppContextMenu.qml: what the menu reads about the app when it
    opens - each time, not from the last open - and what a chosen row does.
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
    // What the stubs were asked to do.
    property var calls: []

    Item { id: anchor; width: 400; height: 400 }

    QtObject {
        id: groupedStub
        property bool editable: true
        property bool canGoBack: false
        property var favoriteFolders: []
        function folderOfMember(sid) { return testCase.folderOf[sid] || "" }
        function addToFolder(folderId, sid) { testCase.calls.push("addToFolder " + folderId + " " + sid) }
        function createFolderFromMembers(sids, name) { testCase.calls.push("newFolder " + sids.join(",") + (name ? " " + name : "")) }
        function folderMembers(folderId) { return [] }
        property var pinned: null
        function pinToActivities(id, ids) { pinned = { id: id, ids: ids } }
    }
    QtObject {
        id: managerStub
        property var sharedFavoritesModel: null
        property var favoritesGroupedModel: groupedStub
        property var favouriteSids: []
        function isFavorite(sid) { return favouriteSids.indexOf(sid) >= 0 }
        function addFavorite(sid) { testCase.calls.push("favorite " + sid) }
        function addFavorites(sids) { sids.forEach(s => testCase.calls.push("favorite " + s)) }
        function removeFavorite(sid) { testCase.calls.push("unfavorite " + sid) }
    }

    Component {
        id: menuComponent
        AppContextMenu {
            anchorItem: anchor
            favoritesManager: managerStub
            foldersEnabled: true
            launcherActions: ({
                pinToTaskManager: df => {}, addToDesktop: df => {}, editMenuItem: sid => {},
                canPinToTaskManager: () => false, canAddToDesktop: () => false, isOnDesktop: df => false
            })
            launchService: ({ appActions: sid => [], launchAction: (sid, name) => {}, isFile: sid => false, isAppFile: sid => false, openWithFor: sid => [] })
            systemActions: ({ canManageInDiscover: sid => false, openInDiscover: sid => {} })
            runner: ({ runAction: (row, action) => { testCase.calls.push("runAction " + row + " " + action); return false } })
        }
    }

    function ids(rows) {
        return rows.map(r => r.type === "separator" ? "---" : r.type === "section" ? "## " + r.text
                        : r.subActions ? "[" + r.text + "]" : r.id).join(" ")
    }

    function test_removeFromFolderFollowsTheFolderOnOpen() {
        var menu = createTemporaryObject(menuComponent, testCase)
        verify(menu)
        testCase.folderOf = { a: "f1" }
        menu.showForApp("a", "", [])
        verify(ids(menu.entries).indexOf("removeFromFolder") >= 0, "in a folder")
        menu.close()
        tryVerify(() => !menu.reopenGuarded, 2000) // past the reopen guard
        testCase.folderOf = {}
        menu.showForApp("a", "", [])
        verify(ids(menu.entries).indexOf("removeFromFolder") < 0, "no longer in a folder")
        menu.close()
    }

    QtObject {
        id: activitiesStub
        property var links: []
        function activities() { return ["act1", "act2"] }
        function linkedActivitiesFor(id) { return links }
        // Read only: pinning goes through the favourites model (#243).
        function setLinkedActivities(id, ids) { testCase.calls.push("WRONG setLinkedActivities") }
    }

    // An activity row toggles against the links as they are when it is
    // picked: pinned to act2 since the menu opened, picking act1 keeps act2.
    function test_anActivityRowTogglesTheLiveLinks() {
        managerStub.sharedFavoritesModel = activitiesStub
        managerStub.favouriteSids = ["a"]
        var menu = createTemporaryObject(menuComponent, testCase, { enableActivities: true })
        activitiesStub.links = []
        menu.showForApp("a", "", [])
        activitiesStub.links = ["act2"] // another launcher pinned it meanwhile
        calls = []
        groupedStub.pinned = null
        menu.run("activity", "act1")
        compare(groupedStub.pinned.id, "applications:a")
        compare(groupedStub.pinned.ids.slice().sort().join(","), "act1,act2")
        compare(calls, [])
        menu.close()
        managerStub.sharedFavoritesModel = null
        managerStub.favouriteSids = []
    }

    // Right-clicking a selected app among several opens the selection menu.
    function test_selectionMenu() {
        var menu = createTemporaryObject(menuComponent, testCase)
        managerStub.favouriteSids = ["b"]
        menu.showForApp("a", "", ["a", "b", "c"])
        compare(menu.context.kind, "selection")
        // One shape for every kind: what a selection does not use is empty,
        // not undefined.
        compare(menu.context.folderId, "")
        compare(menu.context.sourceIndex, -1)
        // The stub's apps have no .desktop file: nothing to copy a path of.
        compare(ids(menu.entries), "addFavorites removeFavorites [Add to Favorites Group] --- launch --- hide --- selection")
        menu.close()
        managerStub.favouriteSids = []
    }

    function test_noFolderRowWithFoldersOff() {
        var menu = createTemporaryObject(menuComponent, testCase, { foldersEnabled: false })
        testCase.folderOf = { a: "f1" }
        menu.showForApp("a", "", [])
        compare(ids(menu.entries), "favorite --- selection edit --- hide")
        menu.close()
        testCase.folderOf = {}
    }

    // A folder chosen for one app favourites it and adds it; for a selection,
    // every selected app.
    function test_addToFolderRuns() {
        var menu = createTemporaryObject(menuComponent, testCase)
        calls = []
        menu.showForApp("a", "", [])
        menu.run("addToFolder", "f2")
        // The folder favourites it (FavoritesStore): no add of its own.
        compare(calls.join("; "), "addToFolder f2 a")
        menu.close()
        tryVerify(() => !menu.reopenGuarded, 2000)
        calls = []
        menu.showForApp("a", "", ["a", "b"])
        menu.run("newFolder", null)
        compare(calls.join("; "), "newFolder a,b New Group")
        menu.close()
    }

    // Every service a single-app row calls, with what it was opened for.
    Component {
        id: fullMenuComponent
        AppContextMenu {
            anchorItem: anchor
            favoritesManager: managerStub
            foldersEnabled: true
            launcherActions: ({
                pinToTaskManager: df => testCase.calls.push("pin " + df),
                addToDesktop: df => testCase.calls.push("desktop " + df),
                editMenuItem: sid => testCase.calls.push("edit " + sid),
                canPinToTaskManager: () => true, canAddToDesktop: () => true,
                isOnDesktop: df => df === "/x/there.desktop"
            })
            launchService: ({
                appActions: sid => sid === "j" ? [{ name: "new", text: "New Window", icon: "" }] : [],
                launchAction: (sid, name) => testCase.calls.push("jump " + sid + " " + name),
                // A file favourite: "/home/u/notes.txt".
                isFile: sid => sid === "/home/u/notes.txt",
                // An app by its .desktop file outside the menu.
                isAppFile: sid => sid === "applications:/opt/tool/tool.desktop",
                openWithFor: sid => sid === "/home/u/notes.txt" ? [{ name: "Kate", icon: "kate", entryPath: "/usr/share/applications/org.kde.kate.desktop" }] : [],
                openWith: (entryPath, sid) => testCase.calls.push("openWith " + entryPath + " " + sid),
                showProperties: sid => testCase.calls.push("properties " + sid)
            })
            systemActions: ({ canManageInDiscover: sid => true, openInDiscover: sid => testCase.calls.push("discover " + sid),
                              copyText: text => testCase.calls.push("copy " + text) })
            runner: ({ runAction: (row, action) => { testCase.calls.push("runAction " + row + " " + action); return false } })
        }
    }

    // A file favourite (#243): "Open With" its applications and
    // "Properties", as Kickoff's file menu, and no "Hide Application"; an
    // app has no Open With or Properties, but can be hidden.
    function test_aFileHasOpenWithAndProperties() {
        var menu = createTemporaryObject(fullMenuComponent, testCase)
        calls = []
        menu.showForApp("/home/u/notes.txt", "", [])
        const openWith = menu.entries.filter(r => r.subActions && r.text === "Open With")[0]
        verify(openWith, "an Open With submenu")
        compare(openWith.subActions.map(r => r.text).join(","), "Kate")
        verify(menu.entries.some(r => r.id === "properties"))
        verify(!menu.entries.some(r => r.id === "hide"), "only an app is hidden")
        let closed = 0
        menu.closeRequested.connect(() => ++closed)
        menu.run("openWith", "/usr/share/applications/org.kde.kate.desktop")
        compare(closed, 1, "opened: the launcher goes")
        menu.run("properties", null)
        compare(calls, ["openWith /usr/share/applications/org.kde.kate.desktop /home/u/notes.txt", "properties /home/u/notes.txt"])
        menu.close()
        tryVerify(() => !menu.reopenGuarded, 2000)
        menu.showForApp("j", "/x/j.desktop", [])
        verify(!menu.entries.some(r => r.id === "properties" || (r.subActions && r.text === "Open With")))
        verify(menu.entries.some(r => r.id === "hide"), "an app is")
        menu.close()
    }

    // On the favourites tab no favourite is hidden, alone or selected -
    // "Remove from Favorites" is the way out; its recents row has the row
    // (greyed out for a favourite: test_aFavoritesHideIsGreyedOut).
    function test_noHideOnTheFavoritesTab() {
        var menu = createTemporaryObject(fullMenuComponent, testCase)
        menu.inFavorites = true
        menu.showForApp("j", "/x/j.desktop", [])
        verify(!menu.entries.some(r => r.id === "hide"), "a favourite")
        menu.close()
        tryVerify(() => !menu.reopenGuarded, 2000)
        menu.showForApp("j", "/x/j.desktop", ["j", "k"])
        verify(!menu.entries.some(r => r.id === "hide"), "a selection")
        menu.close()
        tryVerify(() => !menu.reopenGuarded, 2000)
        menu.showForApp("j", "/x/j.desktop", [], true, true)
        verify(menu.entries.some(r => r.id === "hide"), "the recents row")
        menu.close()
        tryVerify(() => !menu.reopenGuarded, 2000)
        menu.showForApp("j", "/x/j.desktop", ["j", "k"], true, true)
        verify(menu.entries.some(r => r.id === "hide"), "a selection on the recents row")
        menu.close()
    }

    // Outside the favourites tab - the recents row, All, a category - a
    // favourite's Hide is greyed out: hidden, it would stay a favourite
    // nobody saw; removed from them first, it can be. In a selection the
    // others are hidden; only favourites: greyed out too.
    function test_aFavoritesHideIsGreyedOut() {
        var menu = createTemporaryObject(fullMenuComponent, testCase)
        managerStub.favouriteSids = ["j", "k"]
        let hidden = null
        menu.bulkHideRequested.connect(sids => hidden = sids)
        const hideRow = () => menu.entries.find(r => r.id === "hide")
        for (const fromRecents of [true, false]) {
            menu.showForApp("j", "/x/j.desktop", [], true, fromRecents)
            verify(hideRow(), "there")
            verify(!hideRow().enabled, "greyed out, recents " + fromRecents)
            menu.close()
            tryVerify(() => !menu.reopenGuarded, 2000)
        }
        menu.showForApp("j", "/x/j.desktop", ["j", "x"], true, true)
        compare(hideRow().text, "Hide 1 application")
        verify(hideRow().enabled)
        menu.run("hide", null)
        compare(hidden, ["x"])
        menu.close()
        tryVerify(() => !menu.reopenGuarded, 2000)
        menu.showForApp("j", "/x/j.desktop", ["j", "k"])
        compare(hideRow().text, "Hide 2 applications")
        verify(!hideRow().enabled, "only favourites")
        menu.close()
        tryVerify(() => !menu.reopenGuarded, 2000)
        // Hidden before: Unhide, never greyed out.
        menu.appsModel = ({ isHidden: sid => true })
        menu.showForApp("j", "/x/j.desktop", [])
        compare(hideRow().text, "Unhide Application")
        verify(hideRow().enabled, "a hidden favourite can be unhidden")
        menu.close()
        tryVerify(() => !menu.reopenGuarded, 2000)
        menu.appsModel = null
        managerStub.favouriteSids = []
        menu.showForApp("j", "/x/j.desktop", [])
        verify(hideRow().enabled, "no favourite: as ever")
        menu.close()
        tryVerify(() => !menu.reopenGuarded, 2000)
        // The favourites switched off: no favourite to keep.
        managerStub.favouriteSids = ["j"]
        menu.favoritesManager = null
        menu.showForApp("j", "/x/j.desktop", [])
        verify(hideRow().enabled, "no favourites")
        menu.close()
        managerStub.favouriteSids = []
    }

    // An app by its .desktop file outside the menu: no menu entry for the
    // menu editor - the file's properties instead, where its name, icon
    // and command are edited.
    function test_anAppFileHasPropertiesNotEdit() {
        var menu = createTemporaryObject(fullMenuComponent, testCase)
        calls = []
        menu.showForApp("applications:/opt/tool/tool.desktop", "/opt/tool/tool.desktop", [])
        verify(menu.entries.some(r => r.id === "properties"), "properties")
        verify(!menu.entries.some(r => r.id === "edit"), "no Edit Application")
        verify(!menu.entries.some(r => r.subActions && r.text === "Open With"), "no Open With: an app")
        menu.run("properties", null)
        compare(calls, ["properties applications:/opt/tool/tool.desktop"])
        menu.close()
    }

    // A selection with a file in it hides its apps only, and says so.
    function test_aSelectionHidesItsAppsOnly() {
        var menu = createTemporaryObject(fullMenuComponent, testCase)
        let hidden = null
        menu.bulkHideRequested.connect(sids => hidden = sids)
        menu.showForApp("j", "/x/j.desktop", ["j", "/home/u/notes.txt"])
        compare(menu.entries.find(r => r.id === "hide").text, "Hide 1 application")
        menu.run("hide", null)
        compare(hidden, ["j"])
        menu.close()
    }

    function test_singleAppRowsRun() {
        var menu = createTemporaryObject(fullMenuComponent, testCase)
        calls = []
        menu.showForApp("j", "/x/j.desktop", [])
        compare(ids(menu.entries), "jumpAction --- favorite [Add to Favorites Group] --- selection pin addToDesktop edit discover --- hide")
        for (const r of menu.entries) {
            if (r.id && ["jumpAction", "pin", "addToDesktop", "edit", "discover"].indexOf(r.id) >= 0)
                menu.run(r.id, r.arg)
        }
        compare(calls.join("; "), "jump j new; pin /x/j.desktop; desktop /x/j.desktop; edit j; discover j")
        menu.close()
    }

    // A favourite with no .desktop file (a System Settings module): no
    // pin or desktop row that would do nothing.
    function test_noFileNoPinOrDesktop() {
        var menu = createTemporaryObject(fullMenuComponent, testCase)
        menu.showForApp("kcm_mouse", "", [])
        const shown = ids(menu.entries)
        verify(shown.indexOf("pin") < 0 && shown.indexOf("addToDesktop") < 0, shown)
        menu.close()
    }

    // An app already on the desktop is not offered again.
    function test_anAppOnTheDesktopIsNotOfferedAgain() {
        var menu = createTemporaryObject(fullMenuComponent, testCase)
        menu.showForApp("t", "/x/there.desktop", [])
        verify(ids(menu.entries).indexOf("addToDesktop") < 0, ids(menu.entries))
        menu.close()
    }

    // The row does what it said when shown: "Add" adds even if the app was
    // favourited meanwhile elsewhere, never removes.
    function test_theFavoriteRowDoesWhatItSaid() {
        var menu = createTemporaryObject(menuComponent, testCase)
        managerStub.favouriteSids = []
        calls = []
        menu.showForApp("a", "", [])
        const row = menu.entries.filter(r => r.id === "favorite")[0]
        compare(row.arg, "add")
        managerStub.favouriteSids = ["a"] // favourited in another launcher
        menu.run(row.id, row.arg)
        compare(calls.join("; "), "favorite a")
        menu.close()
        managerStub.favouriteSids = []
    }

    // A right-click on the empty area right as its menu closed does not
    // open it again, as for an app (its key was "", which the guard
    // skips).
    function test_theEmptyAreaMenuHasTheReopenGuard() {
        var menu = createTemporaryObject(menuComponent, testCase)
        menu.showForEmptyArea()
        tryVerify(() => menu.opened)
        menu.close()
        tryVerify(() => !menu.opened)
        menu.showForEmptyArea()
        verify(!menu.opened, "at once: stays closed")
        tryVerify(() => !menu.reopenGuarded, 2000)
        menu.showForEmptyArea()
        tryVerify(() => menu.opened, 1000, "later it opens")
        menu.close()
    }

    // "Copy path" goes to the clipboard through SystemActions, not a hidden
    // text field.
    function test_copyPathsUsesTheClipboard() {
        var menu = createTemporaryObject(fullMenuComponent, testCase)
        calls = []
        menu.showForApp("j", "/x/j.desktop", [])
        menu.run("copyPaths", undefined)
        compare(calls.join("; "), "copy /x/j.desktop")
        menu.close()
    }

    // Opened on the recents row, the menu can forget the app's use, or every
    // app's, in KActivities - as Kickoff's (#242). Anywhere else it cannot.
    function test_theRecentsRowCanForget() {
        var menu = createTemporaryObject(menuComponent, testCase, {
            appUsage: {
                forget: sid => testCase.calls.push("forget " + sid),
                forgetAll: () => testCase.calls.push("forgetAll")
            }
        })
        menu.showForApp("a", "", [])
        verify(ids(menu.entries).indexOf("forget") < 0, "not on the grid")
        menu.close()
        tryVerify(() => !menu.reopenGuarded, 2000)
        menu.showForApp("a", "", [], true, true)
        verify(ids(menu.entries).endsWith("--- forget forgetAll"), ids(menu.entries))
        calls = []
        menu.run("forget", undefined)
        menu.run("forgetAll", undefined)
        compare(calls.join("; "), "forget a; forgetAll")
        menu.close()
    }

    // The menu's groups, while arranged in AppGrid (docs/menu-editing.md):
    // an app shown in one (menuFrom) is moved, copied, taken out; "Also In"
    // opens the other group. Not from the menu's groups (menuFrom null), or
    // the menu not editable: none of it.
    QtObject {
        id: menuTreeStub
        property bool editable: true
        function groups() {
            return [{ path: "Games/", name: "Games", depth: 1, takesApps: true },
                    { path: "Office/", name: "Office", depth: 1, takesApps: true }]
        }
        function placesOf(sid) { return sid === "pac" ? ["Games/", "Office/"] : ["Games/"] }
        function moveApps(sids, from, to) { testCase.calls.push("move " + sids.join(",") + " " + from + " " + to); return true }
        function moveAppsUnder(sids, scope, to) { testCase.calls.push("moveAll " + sids.join(",") + " [" + scope + "] " + to); return true }
        function copyApps(sids, to) { testCase.calls.push("copy " + sids.join(",") + " " + to); return true }
        function removeApps(sids, from) { testCase.calls.push("remove " + sids.join(",") + " " + from); return true }
    }
    function test_theMenusGroups() {
        var menu = createTemporaryObject(menuComponent, testCase, { menuTree: menuTreeStub, menuEdits: true, menuFrom: "Games/" })
        let opened = ""
        menu.openMenuGroupRequested.connect(path => opened = path)
        calls = []
        menu.showForApp("pac", "/x/pac.desktop", [])
        verify(ids(menu.entries).indexOf("## Application Menu [Move to Category] [Add to Category] menuRemove [Also In]") >= 0, ids(menu.entries))
        menu.run("menuMove", "Office/")
        menu.run("menuCopy", "Office/")
        menu.run("menuRemove", null)
        menu.run("openMenuGroup", "Office/")
        compare(calls.join("; "), "move pac Games/ Office/; copy pac Office/; remove pac Games/")
        compare(opened, "Office/")
        // A selection: all of it, from the group.
        calls = []
        menu.showForApp("a", "", ["a", "b"])
        verify(ids(menu.entries).indexOf("[Move 2 to Category] [Add 2 to Category]") >= 0, ids(menu.entries))
        menu.run("menuMove", "Office/")
        compare(calls.join("; "), "move a,b Games/ Office/")
        menu.close()
    }
    // In several where it is shown: moved out of all of them, under the
    // scope it was shown in.
    function test_movedOutOfAll() {
        var menu = createTemporaryObject(menuComponent, testCase, { menuTree: menuTreeStub, menuEdits: true, menuFrom: null, menuScope: "" })
        calls = []
        menu.showForApp("pac", "", [])
        verify(ids(menu.entries).indexOf("[Move from All 2 Categories to]") >= 0, ids(menu.entries))
        menu.run("menuMoveAll", "Games/")
        compare(calls.join("; "), "moveAll pac [] Games/")
        menu.close()
    }

    function test_noMenuRowsElsewhere() {
        var menu = createTemporaryObject(menuComponent, testCase, { menuTree: menuTreeStub, menuEdits: false, menuFrom: "Games/" })
        menu.showForApp("pac", "", [])
        verify(ids(menu.entries).indexOf("Move to") < 0 && ids(menu.entries).indexOf("##") < 0, ids(menu.entries))
        menu.close()
        menuTreeStub.editable = false
        menu.menuEdits = true
        menu.showForApp("pac", "", [])
        verify(ids(menu.entries).indexOf("Move to") < 0 && ids(menu.entries).indexOf("##") < 0, ids(menu.entries))
        menuTreeStub.editable = true
        menu.close()
    }

    // A runner's result: the menu is that row's, and its action runs on it.
    function test_aRunnersAction() {
        const menu = createTemporaryObject(menuComponent, testCase)
        testCase.calls = []
        menu.showForRunner(3, [{ text: "Copy", iconName: "edit-copy" }], "")
        compare(menu.context.sourceIndex, 3)
        menu.run("runnerAction", 0)
        compare(testCase.calls, ["runAction 3 0"])
    }
}
