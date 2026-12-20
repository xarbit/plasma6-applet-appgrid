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
    // The KActivities model: read only - a write here is a bug.
    QtObject {
        id: favorites
        function addFavorite(id) { testCase.calls.push("WRONG add " + id) }
        function removeFavorite(id) { testCase.calls.push("WRONG remove " + id) }
    }
    // The favourites (FavoritesGroupedModel): a favourite in any spelling,
    // shown or in a folder the grid is not showing, is one.
    QtObject {
        id: grouped
        property var stored: ({})
        property bool dragging: false
        function isFavorite(id) { return !!stored[id] }
        function cancelDrag() { testCase.calls.push("cancelDrag") }
    }
    QtObject {
        id: grid
        property var dragSource: ownDrag
        property var sharedFavoritesModel: favorites
        property var favoritesGroupedModel: grouped
        // As the favourites' AppGridView has it (AppGridPane).
        property var groupedModel: grouped
        property bool favoritesActive: true
    }

    function make() {
        const c = Qt.createComponent("../../package/contents/ui/widgets/FavoritesReorderArea.qml")
        verify(c.status === Component.Ready, c.errorString())
        return createTemporaryObject(c, testCase, { grid: grid, edgeScroller: scroller })
    }

    function init() {
        calls = []
        grouped.stored = ({})
        ownDrag.sourceStorageId = "a.desktop"
    }

    function test_aNewAppIsAnAdd() {
        const area = make()
        verify(area._isAddFromOtherTab({ source: ownDrag }))
    }

    // Shown, or in a folder the grid is not showing (QA 2026-12-14, QA1).
    function test_aFavouriteIsNoAdd() {
        const area = make()
        grouped.stored = { "applications:a.desktop": true }
        verify(!area._isAddFromOtherTab({ source: ownDrag }))
    }

    // Review 2026-12-14 (second round), F23-GLM: the launcher closing in
    // the middle of a drag-in ends the drag session, and nothing is
    // favourited - the user never dropped it.
    function test_closingMidDragAddsNothing() {
        const c = Qt.createComponent("../../package/contents/ui/widgets/FavoritesReorderArea.qml")
        verify(c.status === Component.Ready, c.errorString())
        const area = c.createObject(testCase, { grid: grid, edgeScroller: scroller })
        area.destroy()
        tryVerify(() => testCase.calls.indexOf("cancelDrag") >= 0)
        compare(calls, ["cancelDrag"])
    }

    function test_aForeignDragIsNoAdd() {
        const area = make()
        verify(!area._isAddFromOtherTab({ source: null }))
    }
}
