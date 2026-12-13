/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    FavoritesManager: the one place favourites are added and removed - the
    prefixing, and the folder clean-up an unfavourite owes (review
    2026-12-13, E8-DS).
*/

import QtQuick
import QtTest

TestCase {
    id: testCase
    name: "FavoritesManager"

    property var calls: []

    QtObject {
        id: favorites
        property int favoriteIdRole: 7
        property var stored: ({})
        function isFavorite(id) { return !!stored[id] }
        function addFavorite(id) { testCase.calls.push("add " + id); stored[id] = true }
        function removeFavorite(id) { testCase.calls.push("remove " + id); delete stored[id] }
    }
    QtObject {
        id: grouped
        function forgetApp(sid) { testCase.calls.push("forget " + sid) }
        function folderOfMember(sid) { return sid === "in.desktop" ? "f1" : "" }
        function removeFromFolder(fid, sid) { testCase.calls.push("out " + fid + " " + sid) }
    }

    function make(withModels) {
        const c = Qt.createComponent("../../package/contents/ui/controllers/FavoritesManager.qml")
        verify(c.status === Component.Ready, c.errorString())
        calls = []
        favorites.stored = ({})
        return createTemporaryObject(c, testCase, withModels === false ? {} : {
            sharedFavoritesModel: favorites, favoritesGroupedModel: grouped
        })
    }

    function test_toggleAddsPrefixedThenRemovesAndForgets() {
        const m = make()
        compare(m.favoriteIdRole, 7)
        m.toggleFavorite("a.desktop")
        verify(m.isFavorite("a.desktop"))
        m.toggleFavorite("a.desktop")
        verify(!m.isFavorite("a.desktop"))
        compare(calls.join("; "), "add applications:a.desktop; remove applications:a.desktop; forget a.desktop")
    }

    function test_ensureFavoriteAddsOnce() {
        const m = make()
        m.ensureFavorite("a.desktop")
        m.ensureFavorite("a.desktop")
        compare(calls.join("; "), "add applications:a.desktop")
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
        compare(m.favoriteIdRole, -1)
        verify(!m.isFavorite("a.desktop"))
        m.toggleFavorite("a.desktop")
        m.removeFromAnyFolder("in.desktop")
        compare(calls.length, 0)
    }
}
