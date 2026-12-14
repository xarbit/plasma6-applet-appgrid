/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    FavoritesReorderArea's add preview: an app dragged in from another view is
    favourited at once and unfavourited if the drag leaves. Only an app that
    is no favourite yet may take that path - one that already is (another
    spelling, or in a folder the grid is not showing) would be unfavourited by
    a drag that merely crossed the grid (QA 2026-12-14, QA1).
*/

import QtQuick
import QtTest

import "../../package/contents/ui/controllers"

TestCase {
    id: testCase
    name: "FavoritesReorderArea"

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
    QtObject {
        id: favorites
        property var stored: ({})
        function isFavorite(id) { return !!stored[id] }
        function addFavorite(id) { testCase.calls.push("add " + id); stored[id] = true }
        function removeFavorite(id) { testCase.calls.push("remove " + id); delete stored[id] }
    }
    QtObject {
        id: grid
        property var dragSource: ownDrag
        property var sharedFavoritesModel: favorites
        property var favoritesGroupedModel: null
        property bool favoritesActive: true
        // The rows the grid shows: a favourite in a hidden folder has none.
        property var rows: []
        function findFavoriteRow(sid) { return rows.indexOf(sid) }
    }

    function make() {
        const c = Qt.createComponent("../../package/contents/ui/widgets/FavoritesReorderArea.qml")
        verify(c.status === Component.Ready, c.errorString())
        return createTemporaryObject(c, testCase, { grid: grid, edgeScroller: scroller })
    }

    function init() {
        calls = []
        favorites.stored = ({})
        grid.rows = []
        ownDrag.sourceStorageId = "a.desktop"
    }

    function test_aNewAppIsAnAdd() {
        const area = make()
        verify(area._isAddFromOtherTab({ source: ownDrag }))
    }

    function test_aShownFavouriteIsNoAdd() {
        const area = make()
        grid.rows = ["a.desktop"]
        verify(!area._isAddFromOtherTab({ source: ownDrag }))
    }

    function test_aFavouriteWithoutARowIsNoAdd() {
        const area = make()
        favorites.stored = { "applications:a.desktop": true }
        verify(!area._isAddFromOtherTab({ source: ownDrag }))
    }

    // Review 2026-12-14 (second round), F23-GLM: the launcher closing in
    // the middle of a drag-in takes the preview favourite back out, as the
    // drag leaving does - the user never dropped it.
    function test_closingMidDragTakesThePreviewBack() {
        const c = Qt.createComponent("../../package/contents/ui/widgets/FavoritesReorderArea.qml")
        verify(c.status === Component.Ready, c.errorString())
        const area = c.createObject(testCase, { grid: grid, edgeScroller: scroller })
        favorites.addFavorite("applications:a.desktop")
        area.addPreviewActive = true
        area.destroy()
        tryVerify(() => testCase.calls.indexOf("remove applications:a.desktop") >= 0)
        verify(!favorites.isFavorite("applications:a.desktop"))
    }

    function test_aForeignDragIsNoAdd() {
        const area = make()
        verify(!area._isAddFromOtherTab({ source: null }))
    }
}
