/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    A folder tile moves as an app tile does (IconMotion): the Grow hover
    lays the tile out larger - its preview drawn at that size, never
    stretched - without moving the label or the drop target; shake-on-open
    plays the configured animation and ends where it began; a finger that
    picks the tile up gets a bounce. Until now a folder tile did not move.
*/

import QtQuick
import QtQuick.Window
import QtTest

import "../../package/contents/ui/widgets"
import "../../package/contents/ui/controllers"
import "../../package/contents/ui/js/constants.js" as Const

TestCase {
    id: testCase
    name: "FolderMotion"
    when: windowShown

    Window {
        width: 300
        height: 300
        visible: true
        Item {
            id: stage
            anchors.fill: parent
        }
    }

    CellStyle {
        id: look
        iconSize: 64
    }
    DragSource { id: drags }

    Component {
        id: folderComponent
        FolderCell {
            width: 120
            height: 120
            folderId: "f-1"
            folderName: "Folder"
            memberIcons: ["user-trash", "user-trash", "user-trash"]
            cellStyle: look
            dragSource: drags
        }
    }

    function make(animation) {
        look.hoverAnimation = animation
        const cell = createTemporaryObject(folderComponent, stage)
        waitForRendering(cell)
        return cell
    }

    function test_growLaysTheTileOutLarger() {
        const cell = make(Const.HoverAnimation.Grow)
        const tile = findChild(cell, "tile")
        const slot = findChild(cell, "tileSlot")
        const target = cell.iconRect
        mouseMove(cell, 60, 40)
        tryCompare(tile, "width", 64 * 1.3, 2000)
        compare(tile.scale, 1, "drawn larger, not scaled")
        compare(slot.width, 64, "the label stays where it was")
        compare(cell.iconRect, target, "the drop target stays")
        mouseMove(cell, 290, 290)
        mouseMove(stage, 290, 290)
        tryCompare(tile, "width", 64, 2000)
    }

    function test_shakeOnOpenPlaysAndComesBack() {
        const cell = make(Const.HoverAnimation.Shake)
        const tile = findChild(cell, "tile")
        cell.shakeRequested()
        tryVerify(() => tile.rotation !== 0, 1000)
        tryCompare(tile, "rotation", 0, 2000)
    }

    function test_aFingerPickingItUpGetsABounce() {
        const cell = make(Const.HoverAnimation.None)
        const tile = findChild(cell, "tile")
        const seq = touchEvent(cell)
        seq.press(0, cell, 60, 40).commit()
        tryVerify(() => tile.scale !== 1, Qt.styleHints.mousePressAndHoldInterval + 1000)
        seq.release(0, cell, 60, 40).commit()
        tryCompare(tile, "scale", 1, 2000)
    }

    // "Show tooltips" off: no tooltip on a folder tile either, as on an app
    // tile (review 2026-12-14 second round, F23-DS).
    function test_noTooltipWithTooltipsOff() {
        const cell = make(0)
        cell.hideLabel = true
        mouseMove(cell, cell.width / 2, cell.height / 2)
        tryVerify(() => cell.hovered)
        verify(cell.toolTipShown, "labels hidden: the name shows on hover")
        look.showTooltips = false
        verify(!cell.toolTipShown, "tooltips off: none")
        look.showTooltips = true
    }
}
