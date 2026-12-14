/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    EdgeAutoScroller scrolls a Flickable while a drag hovers near its top or
    bottom edge, and stops in the middle and at the ends (review 2026-12-14,
    E8-DS).
*/

import QtQuick
import QtQuick.Window
import QtTest

import "../../package/contents/ui/controllers"

TestCase {
    id: testCase
    name: "EdgeAutoScroller"
    when: windowShown
    width: 200
    height: 300

    // TestCase itself is not visible: a window of its own, for the drag.
    Window {
        width: 200
        height: 300
        visible: true
        Flickable {
            id: flick
            width: 200
            height: 300
            contentHeight: 1200
        }
        // Over the view, not in its content: it must not scroll away.
        DropArea {
            id: drop
            anchors.fill: flick
        }
        // The dragged thing, beside the Flickable so its scroll does not
        // move it.
        Item {
            id: dragged
            width: 10
            height: 10
            Drag.active: false
        }
    }

    EdgeAutoScroller {
        id: scroller
        flickable: flick
        dropArea: drop
        edge: 40
        maxPxPerTick: 20
    }

    function hoverAt(y) {
        dragged.x = 100
        dragged.y = y
        dragged.Drag.active = true
    }

    function cleanup() {
        dragged.Drag.active = false
        flick.contentY = 0
    }

    function test_theMiddleDoesNotScroll() {
        hoverAt(150)
        verify(drop.containsDrag)
        verify(!scroller.active)
        wait(100)
        compare(flick.contentY, 0)
    }

    function test_nearTheBottomScrollsDownToTheEnd() {
        hoverAt(295)
        verify(scroller.scrollingDown)
        tryCompare(flick, "contentY", 900, 5000, "scrolled to the end")
        verify(!scroller.active, "stops at the end")
    }

    function test_nearTheTopScrollsUpToTheStart() {
        flick.contentY = 200
        hoverAt(2)
        verify(scroller.scrollingUp)
        tryCompare(flick, "contentY", 0, 5000)
        verify(!scroller.active)
    }

    function test_noDragNoScroll() {
        dragged.Drag.active = false
        verify(!drop.containsDrag)
        verify(!scroller.active)
    }
}
