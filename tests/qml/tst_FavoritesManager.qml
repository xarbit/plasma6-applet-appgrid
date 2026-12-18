/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    FavoritesManager: the one place QML adds and removes favourites - the
    prefixing, a batch toggle, the folder a member leaves (review
    2026-12-13, E8-DS) - through the favourites model alone, which passes
    them to FavoritesStore (#243); the KActivities model it never writes.
*/

import QtQuick
import QtTest

TestCase {
    id: testCase
    name: "FavoritesManager"

    property var calls: []

    // The KActivities model: read only - any write here is a bug.
    QtObject {
        id: favorites
        function addFavorite(id) { testCase.calls.push("WRONG add " + id) }
        function removeFavorite(id) { testCase.calls.push("WRONG remove " + id) }
    }
    QtObject {
        id: grouped
        property var stored: ({})
        function isFavorite(id) { return !!stored[id] }
        function addFavorites(ids) { testCase.calls.push("add " + ids.join(",")); ids.forEach(id => stored[id] = true) }
        function removeFavorite(id) { testCase.calls.push("remove " + id); delete stored[id] }
        function folderOfMember(sid) { return sid === "in.desktop" ? "f1" : "" }
        function removeFromFolder(fid, sid) { testCase.calls.push("out " + fid + " " + sid) }
    }

    function make(withModels) {
        const c = Qt.createComponent("../../package/contents/ui/controllers/FavoritesManager.qml")
        verify(c.status === Component.Ready, c.errorString())
        calls = []
        grouped.stored = ({})
        return createTemporaryObject(c, testCase, withModels === false ? {} : {
            sharedFavoritesModel: favorites, favoritesGroupedModel: grouped
        })
    }

    function test_toggleAddsPrefixedThenRemoves() {
        const m = make()
        m.toggleFavorite("a.desktop")
        verify(m.isFavorite("a.desktop"))
        m.toggleFavorite("a.desktop")
        verify(!m.isFavorite("a.desktop"))
        compare(calls.join("; "), "add applications:a.desktop; remove applications:a.desktop")
    }

    // Ctrl+D on a selection: the missing ones are added; when all are
    // favourites, all go - and the changed ids come back (review 2026-12-15,
    // E5-SO).
    function test_toggleAllAddsMissingThenRemovesAll() {
        const m = make()
        m.toggleFavorite("a.desktop")
        calls = []
        compare(m.toggleAll(["a.desktop", "b.desktop", ""]), ["b.desktop"])
        compare(calls.join("; "), "add applications:b.desktop")
        calls = []
        compare(m.toggleAll(["a.desktop", "b.desktop"]), ["a.desktop", "b.desktop"])
        compare(calls.join("; "), "remove applications:a.desktop; remove applications:b.desktop")
    }

    // A batch goes in one call, in order: the store places them so.
    function test_addFavoritesIsOneCallInOrder() {
        const m = make()
        m.addFavorites(["b.desktop", "", "/home/u/x.txt"])
        compare(calls.join("; "), "add applications:b.desktop,/home/u/x.txt")
    }

    function test_removeFromAnyFolderOnlyWhereItIs() {
        const m = make()
        m.removeFromAnyFolder("in.desktop")
        m.removeFromAnyFolder("loose.desktop")
        compare(calls.join("; "), "out f1 in.desktop")
    }

    // Without the models (no C++ plugin): nothing happens, nothing throws.
    function test_withoutModelsNothing() {
        const m = make(false)
        verify(!m.isFavorite("a.desktop"))
        m.toggleFavorite("a.desktop")
        m.removeFromAnyFolder("in.desktop")
        compare(calls.length, 0)
    }

    // "Remove from Folder" with a real folder model (#243): the member goes
    // to the top level whichever spelling the row gave, and the folder
    // stays, empty, until the user dissolves it.
    function test_removeFromFolderInEitherSpelling() {
        const real = groupedModels.make([{ id: "f1", name: "Folder", members: ["/home/u/a.txt", "b.desktop"] }],
                                        ["folder:f1"], ["/home/u/a.txt", "b.desktop"])
        const c = Qt.createComponent("../../package/contents/ui/controllers/FavoritesManager.qml")
        const m = createTemporaryObject(c, testCase, { sharedFavoritesModel: favorites, favoritesGroupedModel: real })
        m.removeFromAnyFolder("file:///home/u/a.txt")
        compare(real.folderOfMember("/home/u/a.txt"), "")
        m.removeFromAnyFolder("b.desktop")
        compare(real.folderMembers("f1"), [])
        verify(real.indexOfFolder("f1") >= 0, "the folder stays")
        verify(real.indexOfApp("file:///home/u/a.txt") >= 0, "at the top level")
    }
}
