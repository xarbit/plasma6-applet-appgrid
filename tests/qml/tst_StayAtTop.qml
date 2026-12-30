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

import org.kde.kirigami as Kirigami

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

    // The header grows in the layout that also moves the view's origin - the
    // daemon's first open, where the view gets its height - and the first
    // frame is drawn right after it: at its top by then, not one frame later
    // (the grid was drawn with the row half above it, then moved down).
    function test_aGrowingHeaderIsAtItsTopBeforeTheNextFrame() {
        const grid = createTemporaryObject(gridComponent, stage)
        waitForRendering(grid)
        grid.headerHeight = 48
        tryVerify(() => headerShown(grid), 1000)
        grid.headerHeight = 182
        compare(grid.originY, -182)
        verify(headerShown(grid), "at once: contentY " + grid.contentY + " at origin " + grid.originY)
    }

    function test_withoutItTheHeaderEndsUpAboveTheView() {
        // What happened before: the header grows, the view does not follow.
        const grid = createTemporaryObject(gridComponent, stage, { keepTop: false })
        waitForRendering(grid)
        grid.headerHeight = 120
        // Once the view has laid the header out, not after a fixed wait.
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
    // it, and it took that for a scroll.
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

    // The category sections: rows of three heights, scrolled with the
    // wheel as Kirigami.WheelHandler does it (contentY set by hand).
    Component {
        id: sectionsComponent
        ListView {
            id: sections
            anchors.fill: parent
            clip: true
            reuseItems: true
            boundsBehavior: Flickable.StopAtBounds
            Kirigami.WheelHandler { target: sections }
            // A header (the first one lower), rows of apps, now and then a
            // sub-header with a row of its own.
            model: {
                const rows = []
                for (let s = 0; s < 30; ++s) {
                    rows.push(s === 0 ? 1 : 2)
                    for (let r = 0; r < 1 + (s * 7) % 5; ++r)
                        rows.push(0)
                    if (s % 3 === 0)
                        rows.push(3, 0)
                }
                return rows
            }
            header: Item { width: sections.width; height: 120 }
            delegate: Item {
                id: sectionRow
                required property int modelData
                width: ListView.view.width
                height: modelData === 0 ? 100 : modelData === 3 ? 30 : headerText.implicitHeight
                Text {
                    id: headerText
                    visible: sectionRow.modelData === 1 || sectionRow.modelData === 2
                    text: "Header"
                    font.pixelSize: 20
                    topPadding: sectionRow.modelData === 2 ? 26 : 0
                    bottomPadding: 6
                }
            }
            StayAtTop { view: sections; header: sections.headerItem }
        }
    }

    // Scrolled up into the header, the view snaps to the top: no header half
    // shown.
    function test_upIntoTheHeaderSnapsToTheTop() {
        const list = createTemporaryObject(sectionsComponent, stage)
        waitForRendering(list)
        // The first row a little past the top edge, the header out of view.
        list.contentY = list.originY + list.headerItem.height + 20
        wait(100)
        verify(!headerShown(list))
        mouseWheel(list, 200, 150, 0, 120)
        tryVerify(() => headerShown(list), 3000, "a step up into the header goes to the top")
    }

    // Scrolled up fast to the top with the wheel, the view follows the
    // wheel's animation to the end: no snap to the top while it runs,
    // which the next animation step undid - the sections flickered at
    // their top, and their rows were made again and again.
    function test_aWheelScrollToTheTopRunsWithoutJumps() {
        const list = createTemporaryObject(sectionsComponent, stage)
        waitForRendering(list)
        list.contentY = list.originY + list.headerItem.height + 900
        wait(100)
        let last = list.contentY
        let jumps = 0
        const watch = () => {
            if (list.contentY > last + 0.5)
                ++jumps
            last = list.contentY
        }
        list.contentYChanged.connect(watch)
        for (let i = 0; i < 12; ++i) {
            mouseWheel(list, 200, 150, 0, 360)
            wait(16)
        }
        tryVerify(() => headerShown(list), 3000, "at the top in the end")
        wait(300)
        list.contentYChanged.disconnect(watch)
        compare(jumps, 0, "contentY went back down while scrolling up")
        verify(headerShown(list), "still at the top")
    }

    // A jump to the first row from far down (the first category's tab, a
    // key) stops at the header's foot and stays: no snap undoes it.
    function test_aJumpToTheFirstRowIsKept() {
        const list = createTemporaryObject(sectionsComponent, stage)
        waitForRendering(list)
        list.contentY = list.originY + 300
        wait(100)
        compare(list.originY, -list.headerItem.height, "the rows near the top laid out as they are")
        list.positionViewAtIndex(0, ListView.Beginning)
        wait(300)
        const first = list.itemAtIndex(0)
        verify(!!first && Math.abs(first.y - list.contentY) <= 1, "the first row at the top")
        verify(!headerShown(list), "the header left above")
    }
}
