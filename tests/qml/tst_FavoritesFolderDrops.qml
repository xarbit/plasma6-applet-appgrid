/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Files dropped on the favourites from outside (Dolphin, the desktop) and
    the favourites folders (#243). Each test has a real FavoritesGroupedModel
    of its own: folders "f1" (a.desktop, b.desktop) and "f2" (e.desktop),
    then c.desktop and d.desktop at the top level.

    The scenarios:
      - into an open folder: an installed app, a file, several, one that is
        a favourite at the top level (it moves in), one already in the
        folder (nothing changes), one in another folder (it moves here)
      - at the top level: as before, not into any folder
      - nothing: with the favourites not shown, or no file in the drag
      - onto a folder's or an app's icon at the top level, held on:
        tst_GridPanel, which has the cells' geometry; here what the drop
        does then - into the folder, or a new folder with the app; the app
        itself dropped on its own icon makes none
      - inside an open folder there is no such target: the open folder
        takes the drop
      - a favourite of the grid folded the same way (one rule, _foldInto):
        onto a folder, onto an app, several at once
*/

import QtQuick
import QtTest

import "../../package/contents/ui/controllers"

TestCase {
    id: testCase
    name: "FavoritesFolderDrops"

    property var calls: []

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
    // The KActivities model: read only. The favourites change through the
    // favourites model's store alone (#243), whose links groupedModels.log
    // records; a write here is a bug.
    QtObject {
        id: favorites
        function addFavorite(id) { testCase.calls.push("WRONG add " + id) }
        function removeFavorite(id) { testCase.calls.push("WRONG remove " + id) }
    }
    QtObject {
        id: grid
        property var dragSource: ownDrag
        property var sharedFavoritesModel: favorites
        property var favoritesGroupedModel: null
        // The grid's grouped model, as the favourites' AppGridView has it
        // (AppGridPane): the one the gestures edit.
        property var groupedModel: null
        property var model: null
        property bool favoritesActive: true
    }

    function make() {
        const gm = groupedModels.make([{ id: "f1", name: "Folder", members: ["a.desktop", "b.desktop"] },
                                       { id: "f2", name: "Other", members: ["e.desktop"] }],
                                      ["folder:f1", "folder:f2", "app:c.desktop", "app:d.desktop"],
                                      ["a.desktop", "b.desktop", "c.desktop", "d.desktop", "e.desktop"])
        grid.favoritesGroupedModel = gm
        grid.groupedModel = gm
        grid.model = gm
        ownDrag.sourceStorageId = ""
        ownDrag.sourceStorageIds = []
        ownDrag.foldTargetFolderId = ""
        ownDrag.foldTargetStorageId = ""
        calls = []
        const c = Qt.createComponent("../../package/contents/ui/widgets/FavoritesReorderArea.qml")
        verify(c.status === Component.Ready, c.errorString())
        return { area: createTemporaryObject(c, testCase, { grid: grid, edgeScroller: scroller }), gm: gm }
    }

    // A drag from another program: no DragSource of ours, only URLs.
    function external(urls) {
        return { hasUrls: urls.length > 0, urls: urls, x: 0, y: 0, source: null,
                 accepted: false, accept: function() { this.accepted = true } }
    }
    function app(name) { return "file:///usr/share/applications/" + name }
    function members(gm, folderId) {
        const f = gm.favoriteFolders.find(f => f.id === folderId)
        return f ? f.members : []
    }
    function topLevel(gm) {
        gm.resetToRoot()
        const out = []
        for (let i = 0; i < gm.rowCount(); ++i)
            out.push(gm.entryTypeAt(i) === 1 ? "folder:" + gm.folderIdAt(i) : gm.favoriteIdAt(i))
        return out
    }

    function init() {
        grid.favoritesActive = true
    }
    function cleanup() {
        compare(calls, [], "nothing written to KActivities directly")
    }

    function test_anInstalledAppGoesIntoTheOpenFolder() {
        const s = make()
        s.gm.enterFolder("f1")
        const d = external([app("x.desktop")])
        s.area._handleGroupedDrop(d)
        verify(d.accepted)
        compare(groupedModels.log, ["add applications:x.desktop"])
        compare(members(s.gm, "f1"), ["a.desktop", "b.desktop", "x.desktop"])
        verify(topLevel(s.gm).indexOf("applications:x.desktop") < 0, "not at the top level too")
    }

    function test_aFileGoesIntoTheOpenFolder() {
        const s = make()
        s.gm.enterFolder("f1")
        s.area._handleGroupedDrop(external(["file:///home/u/notes.txt"]))
        compare(groupedModels.log, ["add /home/u/notes.txt"])
        compare(members(s.gm, "f1"), ["a.desktop", "b.desktop", "/home/u/notes.txt"], "as KActivities spells it")
    }

    function test_severalGoInInTheirOrder() {
        const s = make()
        s.gm.enterFolder("f1")
        s.area._handleGroupedDrop(external([app("x.desktop"), "file:///home/u/notes.txt", app("y.desktop")]))
        compare(members(s.gm, "f1"), ["a.desktop", "b.desktop", "x.desktop", "/home/u/notes.txt", "y.desktop"])
    }

    // A favourite at the top level, dropped into the folder: it moves in,
    // and is not favourited a second time.
    function test_aTopLevelFavouriteMovesIn() {
        const s = make()
        s.gm.enterFolder("f1")
        s.area._handleGroupedDrop(external([app("c.desktop")]))
        compare(groupedModels.log, [])
        compare(members(s.gm, "f1"), ["a.desktop", "b.desktop", "c.desktop"])
        compare(topLevel(s.gm), ["folder:f1", "folder:f2", "applications:d.desktop"])
    }

    function test_aMemberDroppedOnItsFolderStays() {
        const s = make()
        s.gm.enterFolder("f1")
        s.area._handleGroupedDrop(external([app("a.desktop")]))
        compare(groupedModels.log, [])
        compare(members(s.gm, "f1"), ["a.desktop", "b.desktop"], "not moved to the end")
    }

    function test_anotherFoldersMemberMovesHere() {
        const s = make()
        s.gm.enterFolder("f1")
        s.area._handleGroupedDrop(external([app("e.desktop")]))
        compare(members(s.gm, "f1"), ["a.desktop", "b.desktop", "e.desktop"])
        compare(members(s.gm, "f2"), [])
    }

    // At the top level nothing changes: a new favourite, in no folder.
    function test_atTheTopLevelItIsInNoFolder() {
        const s = make()
        s.area._handleGroupedDrop(external([app("x.desktop")]))
        compare(groupedModels.log, ["add applications:x.desktop"])
        compare(members(s.gm, "f1"), ["a.desktop", "b.desktop"])
        compare(s.gm.folderOfMember("x.desktop"), "")
    }

    // A .desktop file from outside the applications directories (#243) -
    // the desktop, or a folder that is only named "applications" - is an
    // app by its path, as Kickoff links it, never taken for an installed
    // app by its name; it shows and runs only as KDE trusts it.
    function test_aDesktopFileElsewhereIsAnAppByPath() {
        const s = make()
        s.area._handleGroupedDrop(external(["file:///home/u/Desktop/tool.desktop",
                                            "file:///home/u/Downloads/applications/evil.desktop"]))
        compare(groupedModels.log, ["add applications:/home/u/Desktop/tool.desktop", "add applications:/home/u/Downloads/applications/evil.desktop"])
    }

    // A web link from the browser, or any URL KIO can open (#243): its URL,
    // as Kickoff takes one; a scheme KIO does not know is nothing.
    function test_aWebLinkIsItsUrl() {
        const s = make()
        s.area._handleGroupedDrop(external(["https://kde.org/announcements/", "smb://host/share/x.odt", "javascript:alert(1)"]))
        compare(groupedModels.log, ["add https://kde.org/announcements/", "add smb://host/share/x.odt"])
    }

    function test_nothingWithoutTheFavouritesShown() {
        const s = make()
        s.gm.enterFolder("f1")
        grid.favoritesActive = false
        s.area._handleGroupedDrop(external([app("x.desktop")]))
        compare(groupedModels.log, [])
        compare(members(s.gm, "f1"), ["a.desktop", "b.desktop"])
    }

    function test_nothingWithoutAFile() {
        const s = make()
        s.gm.enterFolder("f1")
        const d = external([])
        s.area._handleGroupedDrop(d)
        verify(!d.accepted)
        compare(groupedModels.log, [])
    }

    // Held on an app with the favourites' groups off: no group to make,
    // the drop reorders (QA 2026-12-20, Kingproone: one was made, unseen).
    function test_noGroupFromAnAppWithGroupsOff() {
        const s = make()
        const rowOf = id => {
            for (let i = 0; i < s.gm.rowCount(); ++i) {
                if (s.gm.favoriteIdAt(i) === id)
                    return i
            }
            return -1
        }
        ownDrag.sourceStorageId = "d.desktop"
        s.area._armFold(rowOf("applications:c.desktop"))
        compare(ownDrag.foldTargetStorageId, "c.desktop", "groups on: a group is offered")
        s.gm.groupingEnabled = false
        s.area._armFold(rowOf("applications:c.desktop"))
        compare(ownDrag.foldTargetStorageId, "", "groups off: none")
        s.gm.groupingEnabled = true
    }

    function test_noFolderTargetInsideAnOpenFolder() {
        const s = make()
        s.gm.enterFolder("f1")
        verify(!s.area._externalHover(external([app("x.desktop")])))
        compare(ownDrag.foldTargetFolderId, "")
    }

    // Held on an app's icon (the target the hover armed): a new folder of
    // the app and what was dropped, each favourited once.
    function test_onAnAppANewFolder() {
        const s = make()
        s.area._addExternalUrls(external([app("x.desktop"), "file:///home/u/notes.txt"]), "", "c.desktop")
        compare(groupedModels.log, ["add applications:x.desktop", "add /home/u/notes.txt"])
        const folderId = s.gm.folderOfMember("c.desktop")
        verify(folderId !== "")
        compare(members(s.gm, folderId), ["c.desktop", "x.desktop", "/home/u/notes.txt"])
        compare(topLevel(s.gm).indexOf("applications:c.desktop"), -1, "the app moved in")
    }

    function test_anAppOnItsOwnIconMakesNoFolder() {
        const s = make()
        const before = s.gm.favoriteFolders.length
        s.area._addExternalUrls(external([app("c.desktop")]), "", "c.desktop")
        compare(s.gm.favoriteFolders.length, before)
        compare(s.gm.folderOfMember("c.desktop"), "")
    }

    // Another folder's member held on an app: it moves into the new folder.
    function test_onAnAppAnotherFoldersMemberMoves() {
        const s = make()
        s.area._addExternalUrls(external([app("e.desktop")]), "", "c.desktop")
        const folderId = s.gm.folderOfMember("c.desktop")
        compare(members(s.gm, folderId), ["c.desktop", "e.desktop"])
        compare(members(s.gm, "f2"), [])
    }

    // A favourite of this grid, dragged and held on a target: the same fold.
    function ownFold(area, sids, folderId, targetSid) {
        ownDrag.sourceStorageId = sids[0]
        ownDrag.sourceStorageIds = sids.length > 1 ? sids : []
        ownDrag.foldTargetFolderId = folderId
        ownDrag.foldTargetStorageId = targetSid
        area._handleGroupedDrop({ source: ownDrag, hasUrls: false, urls: [], accept: function() {} })
    }

    function test_aFavouriteFoldsIntoAFolder() {
        const s = make()
        ownFold(s.area, ["c.desktop"], "f1", "")
        compare(members(s.gm, "f1"), ["a.desktop", "b.desktop", "c.desktop"])
        compare(groupedModels.log, [], "already a favourite")
    }

    function test_aFavouriteOnAnAppMakesAFolder() {
        const s = make()
        ownFold(s.area, ["c.desktop"], "", "d.desktop")
        const folderId = s.gm.folderOfMember("c.desktop")
        verify(folderId !== "")
        compare(members(s.gm, folderId), ["d.desktop", "c.desktop"])
    }

    function test_severalFavouritesFoldTogether() {
        const s = make()
        ownFold(s.area, ["c.desktop", "d.desktop"], "f2", "")
        compare(members(s.gm, "f2"), ["e.desktop", "c.desktop", "d.desktop"])
        compare(ownDrag.foldTargetFolderId, "", "the fold is cleared")
    }
}
