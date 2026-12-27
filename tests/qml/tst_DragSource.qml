/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    DragSource.beginDrag: the drag goes live when the icon's picture is
    there, a frame later - with what was dragged when it began, whatever the
    delegate is by then (review 2026-12-21, E1). The picture is a stand-in
    that answers when told to; no real drag starts (Drag.None).
*/

import QtQuick
import QtTest

import "../../package/contents/ui/controllers"

TestCase {
    id: testCase
    name: "DragSource"

    Component {
        id: sourceComponent
        DragSource { Drag.dragType: Drag.None }
    }
    Component {
        id: cellComponent
        Item {
            property string storageId: "a.desktop"
            property string folderId: ""
            property string menuScope: "Games/"
            readonly property DragHandler handler: DragHandler {}
        }
    }

    // The icon: grabToImage's answer, held back.
    QtObject {
        id: icon
        property var answer: null
        function grabToImage(callback) { answer = callback; return true }
    }
    // The handler while the button is held.
    QtObject { id: held; property bool active: true }

    function begin(source, cell, handler) {
        icon.answer = null
        held.active = true
        source.beginDrag(cell, icon, {}, handler, [], [])
        verify(icon.answer !== null)
        verify(!source.isDragInFlight, "not before the picture")
    }

    function test_whatIsDraggedIsReadAsItBegins() {
        const source = createTemporaryObject(sourceComponent, testCase)
        const cell = createTemporaryObject(cellComponent, testCase)
        begin(source, cell, held)
        // The cell shows another app by then (recycled).
        cell.storageId = "b.desktop"
        cell.menuScope = "Office/"
        icon.answer({ url: "" })
        verify(source.isDragInFlight)
        compare(source.sourceStorageId, "a.desktop")
        compare(source.sourceMenuScope, "Games/")
        compare(Array.from(source.draggedStorageIds), ["a.desktop"])
        source.endDrag()
        verify(!source.isDragInFlight)
        compare(source.sourceStorageId, "")
        compare(source.sourceItem, null)
    }

    // Several apps: the stacked picture is drawn a tick later and grabbed;
    // the drag carries every app, read as it began (review 2026-12-27, E4-DS).
    function test_severalAppsGoAsOneStack() {
        const source = createTemporaryObject(sourceComponent, testCase)
        const cell = createTemporaryObject(cellComponent, testCase)
        held.active = true
        icon.answer = null
        source.beginDrag(cell, icon, {}, held, ["a.desktop", "b.desktop"], ["a", "b"])
        compare(icon.answer, null, "the stack is grabbed, not the cell's icon")
        cell.storageId = "c.desktop"
        tryVerify(function() { return source.isDragInFlight }, 2000, "live once the stack is grabbed")
        compare(Array.from(source.draggedStorageIds), ["a.desktop", "b.desktop"])
        compare(source.sourceStorageId, "a.desktop")
        source.endDrag()
    }

    // Let go before the stack was grabbed: no drag.
    function test_severalAppsLetGoEarlyNoDrag() {
        const source = createTemporaryObject(sourceComponent, testCase)
        const cell = createTemporaryObject(cellComponent, testCase)
        held.active = true
        source.beginDrag(cell, icon, {}, held, ["a.desktop", "b.desktop"], ["a", "b"])
        held.active = false
        wait(200)
        verify(!source.isDragInFlight)
        compare(source.sourceStorageId, "")
    }

    // The cell gone, its handler with it: no drag, and no error.
    function test_theCellGoneNoDrag() {
        const source = createTemporaryObject(sourceComponent, testCase)
        const cell = cellComponent.createObject(testCase)
        begin(source, cell, cell.handler)
        cell.destroy()
        wait(0)
        icon.answer({ url: "" })
        verify(!source.isDragInFlight)
        compare(source.sourceStorageId, "")
    }

    // Let go before the picture was there: no drag.
    function test_letGoBeforeThePicture() {
        const source = createTemporaryObject(sourceComponent, testCase)
        const cell = createTemporaryObject(cellComponent, testCase)
        begin(source, cell, held)
        held.active = false
        icon.answer({ url: "" })
        verify(!source.isDragInFlight)
    }
}
