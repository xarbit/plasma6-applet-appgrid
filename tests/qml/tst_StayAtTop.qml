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
            property alias stay: stay
            StayAtTop {
                id: stay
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
        // Once the view has laid the header out, not after a fixed wait
        // (review 2026-12-15, E6-SO).
        tryCompare(grid, "originY", -120)
        wait(0) // the correction StayAtTop defers (Qt.callLater) would have run
        verify(!headerShown(grid))
    }

    function test_aScrolledGridIsLeftWhereItIs() {
        const grid = createTemporaryObject(gridComponent, stage)
        waitForRendering(grid)
        grid.contentY = 400
        grid.headerHeight = 120
        tryCompare(grid, "originY", -120)
        wait(0) // as above
        compare(grid.contentY, 400)
    }

    // Put at its top on close, the view is there when the launcher opens,
    // whatever laid it out in between: a search cleared with the recents
    // row still nothing high left it at the first row of apps, the row
    // above it (reset drift). Settled once: a scroll later is the user's.
    function test_aViewPinnedOnCloseOpensAtItsTop() {
        const grid = createTemporaryObject(gridComponent, stage)
        grid.headerHeight = 120
        waitForRendering(grid)
        grid.stay.pin()
        verify(headerShown(grid))
        // What the reset's relayout did: the apps' first row at the top.
        grid.contentY = 0
        verify(!headerShown(grid))
        grid.stay.settle()
        verify(headerShown(grid), "contentY " + grid.contentY + " originY " + grid.originY)
        grid.contentY = 300
        grid.stay.settle()
        compare(grid.contentY, 300)
    }

    // Not pinned (not reset since it was scrolled): left where it is.
    function test_aViewNotPinnedIsLeftWhereItIs() {
        const grid = createTemporaryObject(gridComponent, stage)
        grid.headerHeight = 120
        waitForRendering(grid)
        grid.contentY = 300
        grid.stay.settle()
        compare(grid.contentY, 300)
    }

    Component {
        id: filteredComponent
        GridView {
            id: fgrid
            property real headerHeight: 0
            anchors.fill: parent
            cellWidth: 100
            cellHeight: 100
            model: ListModel { id: rows }
            function fill(n) {
                rows.clear()
                for (let i = 0; i < n; ++i)
                    rows.append({ n: i })
            }
            delegate: Rectangle { width: 100; height: 100 }
            header: Item { width: fgrid.width; height: fgrid.headerHeight }
            StayAtTop { view: fgrid; header: fgrid.headerItem }
        }
    }

    // A category's tab hides the row and filters the grid; back on All the
    // row and the rows come back, in either order: the row in view. The
    // row first, the grid itself moved contentY before StayAtTop heard of
    // it, and it took that for a scroll (QA 2026-12-20).
    function test_backOnAllTheRowIsInView_data() {
        return [{ tag: "row first", rowFirst: true }, { tag: "rows first", rowFirst: false }]
    }
    function test_backOnAllTheRowIsInView(data) {
        const grid = createTemporaryObject(filteredComponent, stage)
        grid.fill(40)
        grid.headerHeight = 120
        waitForRendering(grid)
        tryVerify(() => headerShown(grid), 1000)
        grid.headerHeight = 0
        grid.fill(6)
        waitForRendering(grid)
        if (data.rowFirst) {
            grid.headerHeight = 120
            grid.fill(40)
        } else {
            grid.fill(40)
            grid.headerHeight = 120
        }
        tryVerify(() => headerShown(grid), 1000, "contentY " + grid.contentY + " originY " + grid.originY)
    }
}
