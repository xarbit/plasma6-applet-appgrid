/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    The launcher closing mid-drag takes the drag back, as leaving the grid
    does: the live reorders and the drag-in preview favourite, which the
    user never dropped (port of main afb7155, review 2026-12-14 second
    round, F23-GLM).
*/

import QtQuick
import QtTest

import "../../package/contents/ui/controllers"

TestCase {
    id: testCase
    name: "FavoritesReorderArea"

    QtObject {
        id: favorites
        property var calls: []
        function moveRow(from, to) { calls = calls.concat(["move " + from + ">" + to]) }
        function removeFavorite(id) { calls = calls.concat(["remove " + id]) }
    }
    DragSource { id: drags }

    GridView {
        id: grid
        property var sharedFavoritesModel: favorites
        property DragSource dragSource: drags
        property bool favoritesActive: true
        function findFavoriteRow(sid) { return -1 }
    }
    DropArea { id: otherDrop }
    EdgeAutoScroller { id: scroller; flickable: grid; dropArea: otherDrop }

    function test_closingMidDragTakesTheDragBack() {
        const c = Qt.createComponent("../../package/contents/ui/widgets/FavoritesReorderArea.qml")
        verify(c.status === Component.Ready, c.errorString())
        const area = c.createObject(grid, { gridView: grid, edgeScroller: scroller })
        favorites.calls = []
        drags.sourceStorageId = "kate.desktop"
        area.pendingMoves = [[0, 2]]
        area.addPreviewActive = true
        area.destroy()
        tryVerify(() => favorites.calls.length === 2)
        compare(favorites.calls, ["move 2>0", "remove applications:kate.desktop"])
        drags.sourceStorageId = ""
    }
}
