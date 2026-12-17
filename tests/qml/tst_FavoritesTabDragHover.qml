/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    A drag over the Favorites tab is refused only when it would add nothing:
    every dragged app is a favourite already. A multi-drag is judged by all
    its apps, not by the cell it was grabbed from (review 2026-12-14,
    F26-GLM).
*/

import QtQuick
import QtTest

import "../../package/contents/ui/controllers"
import "../../package/contents/ui/widgets"

TestCase {
    id: testCase
    name: "FavoritesTabDragHover"

    QtObject {
        id: barStub
        property bool favoritesActive: false
        function isFavorite(id) { return id === "fav" || id === "fav2" }
        function favoritesToggled(on) {}
    }

    Component {
        id: hoverComponent
        Item {
            width: 50; height: 50
            property alias hover: dropArea
            FavoritesTabDragHover { id: dropArea; target: barStub }
        }
    }

    // The real one: what a drag carries is its rule (draggedStorageIds).
    DragSource {
        id: source
    }
    function drag(grabbed, all) {
        source.sourceStorageId = grabbed
        source.sourceStorageIds = all
        return { source: source }
    }

    function test_aMixedDragIsNotBlocked_data() {
        return [
            { tag: "one favourite", grabbed: "fav", all: [], blocked: true },
            { tag: "one new app", grabbed: "new", all: [], blocked: false },
            { tag: "grabbed a favourite, carries a new app", grabbed: "fav", all: ["fav", "new"], blocked: false },
            { tag: "grabbed a new app's cell, all favourites", grabbed: "new", all: ["fav", "fav2"], blocked: true },
        ]
    }
    function test_aMixedDragIsNotBlocked(data) {
        const item = createTemporaryObject(hoverComponent, testCase)
        compare(!!item.hover._blocked(drag(data.grabbed, data.all)), data.blocked)
    }

    // A drag that is not the launcher's own (another item's Drag): nothing
    // it carries is known, so it is not refused here.
    function test_aForeignSourceIsNotBlocked() {
        const item = createTemporaryObject(hoverComponent, testCase)
        verify(!item.hover._blocked({ source: { } }))
    }
}
