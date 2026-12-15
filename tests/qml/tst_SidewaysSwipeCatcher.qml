/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    A sideways touchpad scroll swipes out of an open folder wherever the
    pointer is in the launcher: built as the daemon builds its window - a
    Plasma window with the panel as its mainItem, inside the frame's
    padding - the scroll over that padding, left of the panel, reaches the
    swipe too (QA 2026-12-14, QA8: near the window's left edge it did
    nothing).
*/

import QtQuick
import QtTest
import org.kde.plasma.core as PlasmaCore

import "../../package/contents/ui/widgets"

TestCase {
    id: testCase
    name: "SidewaysSwipeCatcher"
    when: windowShown

    property int backs: 0

    PlasmaCore.Window {
        id: win
        width: 400
        height: 300
        visible: true

        SidewaysSwipeCatcher {
            id: catcher
            parent: win.contentItem
            anchors.fill: parent
            z: -1
            swipe: folderSwipe
        }
        mainItem: Item {
            id: panel
            implicitWidth: 352
            implicitHeight: 252
            PageSwipe {
                id: folderSwipe
                anchors.fill: parent
                canGoBack: true
                onBackRequested: testCase.backs++
            }
        }
    }

    function init() {
        backs = 0
        folderSwipe.canGoBack = true
        catcher.swipe = folderSwipe
        waitForRendering(win.contentItem)
    }

    function sideways(x, y) {
        for (let i = 0; i < 10; ++i) {
            mouseWheel(win.contentItem, x, y, 40, 0)
            wait(10)
        }
    }

    function test_theEdgeLeftOfThePanelSwipes() {
        const edge = win.contentItem.mapFromItem(panel, 0, 0)
        verify(edge.x >= 2, "the panel sits inside the frame's padding: " + edge.x)
        sideways(edge.x / 2, win.height / 2)
        tryCompare(testCase, "backs", 1, 2000)
    }

    // A touchpad scroll: pixel deltas, in phases (begin, updates, end).
    function test_aTouchpadScrollOnTheEdgeSwipes() {
        const edge = win.contentItem.mapFromItem(panel, 0, 0)
        touchpad.scroll(win.contentItem, edge.x / 2, win.height / 2, 30, 0, 8)
        tryCompare(testCase, "backs", 1, 2000)
    }

    function test_upAndDownPassesBy() {
        for (let i = 0; i < 5; ++i)
            mouseWheel(win.contentItem, 5, win.height / 2, 0, -120)
        compare(folderSwipe.offset, 0)
        wait(300)
        compare(backs, 0)
    }

    function test_noFolderOpenTakesNothing() {
        catcher.swipe = null
        sideways(5, win.height / 2)
        wait(300)
        compare(backs, 0)
    }
}
