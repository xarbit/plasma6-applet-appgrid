/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    The grid's gestures on the menu's groups, while the system categories
    are arranged in AppGrid (docs/menu-editing.md, #241): the favourites'
    FavoritesReorderArea, on a grid that is not the favourites tab, speaking
    to the grouped model's interface (AbstractGroupedModel) only. A stand-in
    model records what it is asked.

    The scenarios:
      - an app held on an app: a new group of the two
      - an app held on a group: into it
      - a group held on a group: into it (groups hold groups, nestedGroups)
      - a group held on an app, or on itself: no fold
      - inside a group the same (the favourites' fold only at the top)
      - a reorder: the session committed
      - a group that takes no app (the menu's "Lost & Found"): no app
        folds into it
      - a file from another program: refused
      - what only the favourites do never happens: no app added, no
        session for one "from another tab"
      - an app taken up out of its group (DrillBar) and dropped a level
        higher: moved from its group - into a group, into a new group with
        an app, or into the group open
*/

import QtQuick
import QtTest

import "../../package/contents/ui/controllers"

TestCase {
    id: testCase
    name: "MenuGroupDrops"

    DragSource {
        id: ownDrag
    }
    Flickable {
        id: flick
    }
    DropArea {
        id: drop
    }
    EdgeAutoScroller {
        id: scroller
        flickable: flick
        dropArea: drop
    }

    // MenuTreeModel's gesture interface, recording. Rows: the group
    // "Games/Arcade/", then the apps chess and pac.
    QtObject {
        id: menu
        property var log: []
        property bool canGoBack: false
        property string currentPath: "Games/"
        property bool dragging: false
        readonly property bool nestedGroups: true
        function entryTypeAt(row) { return row === 0 ? 1 : 0 }
        function folderIdAt(row) { return row === 0 ? "Games/Arcade/" : "" }
        function favoriteIdAt(row) { return ["", "applications:chess.desktop", "applications:pac.desktop"][row] }
        function folderOfMember(sid) { return "Games/" }
        // "Games/Arcade/" taking no app stands for the menu's "Lost & Found".
        property bool arcadeTakesApps: true
        // And the open one, "Games/", when it is that one.
        property bool openTakesApps: true
        function acceptsApps(folderId) {
            return folderId === "Games/" ? openTakesApps : folderId !== "Games/Arcade/" || arcadeTakesApps
        }
        function addToFolder(folderId, sid) { log.push("addToFolder " + folderId + " " + sid) }
        function createFolderFromMembers(sids, name) { log.push("create " + sids.join(",") + " " + name); return "Games/New Group/" }
        function moveFolderInto(folderId, into) { log.push("moveFolderInto " + folderId + " " + into); return true }
        function moveApps(sids, from, to) { log.push("moveApps " + sids.join(",") + " " + from + " " + to); return true }
        function cancelDrag() { dragging = false }
        function commitDrag() { log.push("commitDrag"); dragging = false }
        // The favourites' own: never asked here.
        function addFavorites(ids) { log.push("WRONG addFavorites") }
        function beginDragNew(sid, row) { log.push("WRONG beginDragNew"); return false }
        function isFavorite(id) { log.push("WRONG isFavorite"); return false }
    }
    QtObject {
        id: grid
        property var dragSource: ownDrag
        property var sharedFavoritesModel: null
        property var favoritesGroupedModel: null
        property var groupedModel: menu
        property var model: menu
        property bool favoritesActive: false
    }

    function make() {
        menu.log = []
        menu.arcadeTakesApps = true
        menu.openTakesApps = true
        menu.canGoBack = false
        menu.dragging = false
        ownDrag.sourceStorageId = ""
        ownDrag.sourceStorageIds = []
        ownDrag.sourceFolderId = ""
        ownDrag.foldTargetFolderId = ""
        ownDrag.foldTargetStorageId = ""
        ownDrag.Drag.active = false
        const c = Qt.createComponent("../../package/contents/ui/widgets/FavoritesReorderArea.qml")
        verify(c.status === Component.Ready, c.errorString())
        return createTemporaryObject(c, testCase, { grid: grid, edgeScroller: scroller })
    }

    // Dragged from this grid (an app, or a group) and held on a target.
    function ownFold(area, sid, folderId, targetSid) {
        ownDrag.sourceStorageId = sid
        ownDrag.foldTargetFolderId = folderId
        ownDrag.foldTargetStorageId = targetSid
        area._handleGroupedDrop({ source: ownDrag, hasUrls: false, urls: [], accept: function() {} })
    }

    function test_anAppOnAnAppMakesAGroup() {
        const area = make()
        ownFold(area, "chess.desktop", "", "pac.desktop")
        compare(menu.log, ["create pac.desktop,chess.desktop "])
    }

    function test_anAppOnAGroupGoesIn() {
        const area = make()
        ownFold(area, "chess.desktop", "Games/Arcade/", "")
        compare(menu.log, ["addToFolder Games/Arcade/ chess.desktop"])
    }

    // Groups hold groups: a group held on a group goes in.
    function test_aGroupOnAGroupGoesIn() {
        const area = make()
        ownDrag.sourceFolderId = "Games/Retro/"
        verify(area._canFold, "a group folds where groups hold groups")
        ownFold(area, "", "Games/Arcade/", "")
        compare(menu.log, ["moveFolderInto Games/Retro/ Games/Arcade/"])
    }

    // A file dragged from another program is the favourites' to take:
    // refused here, with the favourites off as well - it threw on their
    // null model on every move.
    function test_aFileFromOutsideIsRefused() {
        const area = make()
        let accepted = false
        const drag = { hasUrls: true, urls: ["file:///x"], x: 0, y: 0, accept: () => accepted = true }
        compare(grid.favoritesGroupedModel, null)
        verify(!area._externalHover(drag))
        verify(!accepted)
        compare(menu.log, [])
    }

    // A group never folds with an app into a new one, nor into itself.
    function test_aGroupOnAnAppOrItselfFoldsNot() {
        const area = make()
        ownDrag.sourceFolderId = "Games/Retro/"
        area._armFold(1)
        compare(ownDrag.foldTargetStorageId, "")
        compare(ownDrag.foldTargetFolderId, "")
        ownDrag.sourceFolderId = "Games/Arcade/"
        area._armFold(0)
        compare(ownDrag.foldTargetFolderId, "", "not into itself")
        ownDrag.sourceFolderId = "Games/Retro/"
        area._armFold(0)
        compare(ownDrag.foldTargetFolderId, "Games/Arcade/")
    }

    // Inside a group the same: the favourites fold only at their top level.
    function test_insideAGroupToo() {
        const area = make()
        menu.canGoBack = true
        ownDrag.sourceStorageId = "chess.desktop"
        verify(area._canFold)
        ownFold(area, "chess.desktop", "", "pac.desktop")
        compare(menu.log, ["create pac.desktop,chess.desktop "])
    }

    function test_aReorderIsCommitted() {
        const area = make()
        menu.dragging = true
        ownFold(area, "chess.desktop", "", "")
        compare(menu.log, ["commitDrag"])
    }

    // Not the favourites tab: no app is "added from another tab", none
    // favourited on a drop without a session.
    function test_nothingOnlyTheFavouritesDo() {
        const area = make()
        ownDrag.sourceStorageId = "chess.desktop"
        verify(!area._isAddFromOtherTab({ source: ownDrag }))
        ownFold(area, "chess.desktop", "", "")
        compare(menu.log, [])
    }

    // A group that takes no app (the menu's "Lost & Found"): no fold of an
    // app into it - one moved in would leave the menu. A group still goes in.
    function test_noAppIntoAGroupThatTakesNone() {
        const area = make()
        menu.arcadeTakesApps = false
        ownDrag.sourceStorageId = "chess.desktop"
        area._armFold(0)
        compare(ownDrag.foldTargetFolderId, "")
        ownDrag.sourceStorageId = ""
        ownDrag.sourceFolderId = "Games/Retro/"
        area._armFold(0)
        compare(ownDrag.foldTargetFolderId, "Games/Arcade/")
    }

    // Inside a group that takes no app no two apps make a new one.
    function test_noNewGroupWhereNoAppGoes() {
        const area = make()
        ownDrag.sourceStorageId = "chess.desktop"
        area._armFold(2)
        compare(ownDrag.foldTargetStorageId, "pac.desktop")
        menu.openTakesApps = false
        area._armFold(2)
        compare(ownDrag.foldTargetStorageId, "")
    }

    // Taken up out of "Games/Retro/" (the Back header) and dropped in
    // "Games/": moved from where it came from - the menu's own moves would
    // look for it in the group open, and find nothing.
    function test_anAppFromAnotherGroup_data() {
        return [
            { tag: "on a group", folder: "Games/Arcade/", target: "",
              log: ["moveApps chess.desktop Games/Retro/ Games/Arcade/"] },
            { tag: "on an app", folder: "", target: "pac.desktop",
              log: ["create pac.desktop ", "moveApps chess.desktop Games/Retro/ Games/New Group/"] },
            { tag: "on free space", folder: "", target: "",
              log: ["moveApps chess.desktop Games/Retro/ Games/"] }
        ]
    }
    function test_anAppFromAnotherGroup(data) {
        const area = make()
        ownDrag.sourceStorageId = "chess.desktop"
        ownDrag.sourceStorageIds = ["chess.desktop"]
        area._fromPath = "Games/Retro/"
        ownFold(area, "chess.desktop", data.folder, data.target)
        compare(menu.log, data.log)
    }

    // The group the drag began in is remembered as it begins - a drag of
    // this grid's cells only, not of the recents row or another view.
    function test_whereTheDragBeganIsRemembered() {
        const view = Qt.createQmlObject("import QtQuick; Item { property var dragSource; property var sharedFavoritesModel: null; property var favoritesGroupedModel: null; property var groupedModel; property var model; property bool favoritesActive: false }", testCase)
        view.dragSource = ownDrag
        view.groupedModel = menu
        view.model = menu
        const cell = Qt.createQmlObject("import QtQuick; Item {}", view)
        const elsewhere = Qt.createQmlObject("import QtQuick; Item {}", testCase)
        const c = Qt.createComponent("../../package/contents/ui/widgets/FavoritesReorderArea.qml")
        const area = createTemporaryObject(c, testCase, { grid: view, edgeScroller: scroller })
        menu.currentPath = "Games/Retro/"
        ownDrag.sourceItem = cell
        ownDrag.Drag.active = true
        compare(area._fromPath, "Games/Retro/")
        ownDrag.Drag.active = false
        compare(area._fromPath, null)
        ownDrag.sourceItem = elsewhere
        ownDrag.Drag.active = true
        compare(area._fromPath, null, "not a cell of this grid")
        ownDrag.Drag.active = false
        ownDrag.sourceItem = null
        menu.currentPath = "Games/"
        view.destroy()
        elsewhere.destroy()
    }

    // A group taken up out of "Games/Retro/" and dropped on free space in
    // "Games/": moved into the group open, by its path; held on a group,
    // into that one.
    function test_aGroupFromAnotherGroup() {
        const area = make()
        ownDrag.sourceFolderId = "Games/Retro/Pinball/"
        area._fromPath = "Games/Retro/"
        ownFold(area, "", "", "")
        compare(menu.log, ["moveFolderInto Games/Retro/Pinball/ Games/"])
        menu.log = []
        ownFold(area, "", "Games/Arcade/", "")
        compare(menu.log, ["moveFolderInto Games/Retro/Pinball/ Games/Arcade/"])
    }

    // Free space in a group that takes no app: nothing moves into it.
    function test_noAppFromAnotherGroupWhereNoneGoes() {
        const area = make()
        menu.openTakesApps = false
        ownDrag.sourceStorageIds = ["chess.desktop"]
        area._fromPath = "Games/Retro/"
        ownFold(area, "chess.desktop", "", "")
        compare(menu.log, [])
    }
}
