/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Touch on a grid of app cells and of folder tiles (CellGestures): a swipe
    scrolls the grid and leaves the icons alone; a long press picks an icon
    up - moved, it drags; released, it asks for the menu; a tap opens. Mouse
    and touchpad keep dragging past a small threshold. On the code before,
    every swipe dragged an icon.
*/

import QtQuick
import QtQuick.Window
import QtTest

import "../../package/contents/ui/widgets"
import "../../package/contents/ui/controllers"

TestCase {
    id: testCase
    name: "TouchGestures"
    when: windowShown

    Window {
        id: window
        width: 400
        height: 400
        visible: true
        Item {
            id: stage
            anchors.fill: parent
        }
    }

    CellStyle { id: look }

    Component {
        id: gridComponent
        Item {
            id: root
            anchors.fill: parent
            property alias grid: grid
            property alias dragSource: dragSource
            property var clicks: []
            DragSource { id: dragSource }
            GridView {
                id: grid
                anchors.fill: parent
                cellWidth: 100
                cellHeight: 100
                model: 60
                delegate: AppIconDelegate {
                    required property int index
                    width: 100
                    height: 100
                    appName: "App " + index
                    appIcon: "user-trash"
                    storageId: "app-" + index + ".desktop"
                    cellStyle: look
                    dragSource: root.dragSource
                    onClicked: mouse => root.clicks.push(index + (mouse.button === Qt.RightButton ? " menu" : " open"))
                }
            }
        }
    }

    // The same grid of folder tiles.
    Component {
        id: folderGridComponent
        Item {
            id: froot
            anchors.fill: parent
            property alias grid: fgrid
            property var clicks: []
            DragSource { id: fdragSource }
            GridView {
                id: fgrid
                anchors.fill: parent
                cellWidth: 100
                cellHeight: 100
                model: 60
                delegate: FolderCell {
                    required property int index
                    width: 100
                    height: 100
                    folderId: "f-" + index
                    folderName: "Folder " + index
                    memberIcons: ["user-trash", "user-trash"]
                    cellStyle: look
                    dragSource: fdragSource
                    onClicked: froot.clicks.push(index + " open")
                    onContextRequested: froot.clicks.push(index + " menu")
                }
            }
        }
    }

    function makeFolders() {
        const root = createTemporaryObject(folderGridComponent, stage)
        waitForRendering(root)
        return root
    }

    function make() {
        const root = createTemporaryObject(gridComponent, stage)
        waitForRendering(root)
        return root
    }

    // A finger moving from (x, y0) to (x, y1) in small steps.
    function swipe(target, x, y0, y1) {
        const seq = touchEvent(target)
        seq.press(0, target, x, y0).commit()
        const steps = 12
        for (let i = 1; i <= steps; ++i) {
            seq.move(0, target, x, y0 + (y1 - y0) * i / steps).commit()
            wait(10)
        }
        seq.release(0, target, x, y1).commit()
    }

    function longPressThenMove(target, x, y, dx, dy) {
        const seq = touchEvent(target)
        seq.press(0, target, x, y).commit()
        wait(Qt.styleHints.mousePressAndHoldInterval + 200)
        for (let i = 1; i <= 6; ++i) {
            seq.move(0, target, x + dx * i / 6, y + dy * i / 6).commit()
            wait(10)
        }
        return seq
    }

    // Whether any cell started a drag: its handler went active.
    function anyDragging(root) {
        for (const cell of root.grid.contentItem.children)
            if (cell.dragging)
                return true
        return false
    }

    function test_aSwipeScrollsTheGridAndMovesNoIcon_data() {
        return [
            { tag: "straight, small steps", step: 3, dx: 0 },
            { tag: "straight, large steps", step: 25, dx: 0 },
            { tag: "diagonal", step: 8, dx: 4 },
            { tag: "sideways first", step: 6, dx: 12 },
        ]
    }
    function test_aSwipeScrollsTheGridAndMovesNoIcon(data) {
        const root = make()
        let dragged = false
        const seq = touchEvent(root.grid)
        let x = 150, y = 350
        seq.press(0, root.grid, x, y).commit()
        while (y > 60) {
            y -= data.step
            x += data.dx
            seq.move(0, root.grid, Math.min(x, 390), y).commit()
            dragged = dragged || anyDragging(root)
            wait(8)
        }
        seq.release(0, root.grid, Math.min(x, 390), y).commit()
        verify(!dragged, "no icon moved")
        verify(root.grid.contentY > 100, "the grid scrolled")
        compare(root.clicks, [], "nothing opened")
    }

    function test_aLongPressThenAMoveDragsTheIcon() {
        const root = make()
        const cell = root.grid.itemAtIndex(5)
        const g = findChild(cell, "touchDrag")
        const seq = touchEvent(root.grid)
        seq.press(0, root.grid, 150, 150).commit()
        wait(Qt.styleHints.mousePressAndHoldInterval + 200)
        for (let i = 1; i <= 6; ++i) {
            seq.move(0, root.grid, 150, 150 + 80 * i / 6).commit()
            wait(10)
        }
        verify(root.grid.itemAtIndex(5).dragging, "the long-pressed icon drags")
        compare(root.grid.contentY, 0, "the grid did not scroll")
        seq.release(0, root.grid, 150, 230).commit()
        tryVerify(() => !anyDragging(root))
    }

    // Both kinds of tile answer a gesture the same (review 2026-12-14,
    // R1-DS (F2): the app tile handles the pointer with a MouseArea, the
    // folder tile with TapHandlers).
    function kinds_data() {
        return [{ tag: "app" }, { tag: "folder" }]
    }
    function makeKind(data) {
        return data.tag === "folder" ? makeFolders() : make()
    }

    function test_aLongPressReleasedAsksForTheMenu_data() { return kinds_data() }
    function test_aLongPressReleasedAsksForTheMenu(data) {
        const root = makeKind(data)
        const seq = touchEvent(root.grid)
        seq.press(0, root.grid, 150, 150).commit()
        wait(Qt.styleHints.mousePressAndHoldInterval + 200)
        seq.release(0, root.grid, 150, 150).commit()
        tryCompare(root, "clicks", ["5 menu"], 2000)
        verify(!anyDragging(root))
    }

    function test_aTapOpens_data() { return kinds_data() }
    function test_aTapOpens(data) {
        const root = makeKind(data)
        const seq = touchEvent(root.grid)
        seq.press(0, root.grid, 150, 150).commit()
        seq.release(0, root.grid, 150, 150).commit()
        tryCompare(root, "clicks", ["5 open"], 2000)
    }

    function test_theMouseStillDragsPastTheThreshold_data() { return kinds_data() }
    function test_theMouseStillDragsPastTheThreshold(data) {
        const root = makeKind(data)
        mousePress(root.grid, 150, 150)
        for (let i = 1; i <= 6; ++i) {
            mouseMove(root.grid, 150 + i * 10, 150, -1, Qt.LeftButton)
        }
        verify(root.grid.itemAtIndex(5).dragging)
        mouseRelease(root.grid, 210, 150)
    }

    // A long press with the mouse asks for the menu at once, on release
    // nothing more; a right click too.
    function test_aMouseLongPressAndARightClickAskForTheMenu_data() { return kinds_data() }
    function test_aMouseLongPressAndARightClickAskForTheMenu(data) {
        const root = makeKind(data)
        mousePress(root.grid, 150, 150)
        wait(Qt.styleHints.mousePressAndHoldInterval + 200)
        mouseRelease(root.grid, 150, 150)
        tryCompare(root, "clicks", ["5 menu"], 2000)
        verify(!anyDragging(root))
        mouseClick(root.grid, 250, 150, Qt.RightButton)
        tryCompare(root, "clicks", ["5 menu", "6 menu"], 2000)
    }

    // Folder tiles: the same gestures.
    function test_foldersScrollUnderASwipeAndPickUpOnALongPress() {
        const root = makeFolders()
        let dragged = false
        let seq = touchEvent(root.grid)
        seq.press(0, root.grid, 150, 350).commit()
        for (let y = 340; y > 60; y -= 8) {
            seq.move(0, root.grid, 150, y).commit()
            dragged = dragged || anyDragging(root)
            wait(8)
        }
        seq.release(0, root.grid, 150, 60).commit()
        verify(!dragged, "no folder moved")
        verify(root.grid.contentY > 100, "the grid scrolled")

        root.grid.contentY = 0
        seq = touchEvent(root.grid)
        seq.press(0, root.grid, 150, 150).commit()
        wait(Qt.styleHints.mousePressAndHoldInterval + 200)
        seq.release(0, root.grid, 150, 150).commit()
        tryCompare(root, "clicks", ["5 menu"], 2000)

        seq = touchEvent(root.grid)
        seq.press(0, root.grid, 150, 150).commit()
        wait(Qt.styleHints.mousePressAndHoldInterval + 200)
        for (let i = 1; i <= 6; ++i) {
            seq.move(0, root.grid, 150, 150 + 80 * i / 6).commit()
            wait(10)
        }
        verify(root.grid.itemAtIndex(5).dragging, "the long-pressed folder drags")
        seq.release(0, root.grid, 150, 230).commit()
    }
}
