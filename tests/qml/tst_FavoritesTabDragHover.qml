/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    A drag over the Favorites tab is refused only when it would add nothing:
    every dragged app is a favourite already. A multi-drag is judged by all
    its apps, not by the cell it was grabbed from. Refused there, it is
    free again once it leaves the tab.
*/

import QtQuick
import QtQuick.Window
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

    Window {
        id: win
        width: 300
        height: 100
        visible: true
        Item {
            id: stage
            anchors.fill: parent
            // The panel-wide removal under it, as in GridPanel.
            FavoriteRemoveArea {
                anchors.fill: parent
                z: -10
                dragSource: source
                favoritesManager: QtObject {
                    function isFavorite(id) { return barStub.isFavorite(id) }
                }
            }
            Item {
                id: tab
                width: 50; height: 50
                FavoritesTabDragHover { id: tabHover; target: barStub }
            }
            Item {
                id: dragged
                width: 10; height: 10
                x: 250; y: 20
                Drag.source: source
                Drag.hotSpot.x: 5
                Drag.hotSpot.y: 5
            }
        }
    }

    // A favourite dragged over the tab is refused there - and when it goes
    // on, back to the grid, the refusal goes with it: the drag could not be
    // dropped to remove the favourite any more.
    function test_theRefusalEndsWhenTheDragLeaves() {
        drag("fav", [])
        source.blockedOnFavoritesTab = false
        dragged.x = 250
        dragged.Drag.active = true
        dragged.x = 20
        tryVerify(() => source.blockedOnFavoritesTab, 2000, "refused over the tab")
        verify(!source.dropWillRemove, "nothing armed over the tab")
        dragged.x = 250
        tryVerify(() => !source.blockedOnFavoritesTab, 2000, "free again off the tab")
        // On over the empty space, the removal takes it: the ✕, and a drop
        // there removes.
        dragged.x = 240
        tryVerify(() => source.dropWillRemove, 2000, "the removal armed")
        dragged.Drag.active = false
        source.blockedOnFavoritesTab = false
        source.dropWillRemove = false
    }

    // Dropped over the tab while refused: not taken, nothing happens.
    function test_aRefusedDropIsNotTaken() {
        drag("fav", [])
        dragged.x = 20
        dragged.Drag.active = true
        tryVerify(() => source.blockedOnFavoritesTab, 2000)
        compare(dragged.Drag.drop(), Qt.IgnoreAction)
        dragged.Drag.active = false
        dragged.x = 250
        source.blockedOnFavoritesTab = false
    }

    // A drag that is not the launcher's own (another item's Drag): nothing
    // it carries is known, so it is not refused here.
    function test_aForeignSourceIsNotBlocked() {
        const item = createTemporaryObject(hoverComponent, testCase)
        verify(!item.hover._blocked({ source: { } }))
    }
}
