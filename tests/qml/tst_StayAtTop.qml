/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    StayAtTop: a grid at its top stays there when its header (the recently
    used row) grows after the first layout - a cold start fills the recents
    late, and the row showed only from the second open. A grid scrolled down
    is left where it is.
*/

import QtQuick
import QtQuick.Window
import QtTest

import "../../package/contents/ui/controllers"

TestCase {
    id: testCase
    name: "StayAtTop"
    when: windowShown

    Window {
        width: 400
        height: 300
        visible: true
        Item {
            id: stage
            anchors.fill: parent
        }
    }

    Component {
        id: gridComponent
        GridView {
            id: grid
            property bool keepTop: true
            property real headerHeight: 0
            anchors.fill: parent
            cellWidth: 100
            cellHeight: 100
            model: 40
            delegate: Rectangle { width: 100; height: 100 }
            header: Item { width: grid.width; height: grid.headerHeight }
            StayAtTop {
                view: grid
                header: grid.headerItem
                Component.onCompleted: if (!grid.keepTop) view = null
            }
        }
    }

    function headerShown(grid) {
        return grid.contentY <= grid.originY + 0.5
    }

    function test_aHeaderGrowingLateStaysInView() {
        const grid = createTemporaryObject(gridComponent, stage)
        waitForRendering(grid)
        grid.headerHeight = 120
        tryVerify(() => headerShown(grid), 1000)
        compare(grid.originY, -120)
    }

    function test_withoutItTheHeaderEndsUpAboveTheView() {
        // What happened before: the header grows, the view does not follow.
        const grid = createTemporaryObject(gridComponent, stage, { keepTop: false })
        waitForRendering(grid)
        grid.headerHeight = 120
        wait(50)
        verify(!headerShown(grid))
    }

    function test_aScrolledGridIsLeftWhereItIs() {
        const grid = createTemporaryObject(gridComponent, stage)
        waitForRendering(grid)
        grid.contentY = 400
        grid.headerHeight = 120
        wait(50)
        compare(grid.contentY, 400)
    }
}
