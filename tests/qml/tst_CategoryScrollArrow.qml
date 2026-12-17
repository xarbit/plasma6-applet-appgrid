/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    The category bar's scroll arrow with open-on-hover: a cursor resting on
    it pages after its dwell, not at once, and again only after its repeat
    (its own timing since review 2026-12-15, E9-SO).
*/

import QtQuick
import QtQuick.Window
import QtTest

import "../../package/contents/ui/widgets"

TestCase {
    id: testCase
    name: "CategoryScrollArrow"
    when: windowShown

    // When each page came.
    property var pages: []

    Window {
        width: 200
        height: 100
        visible: true
        Item {
            id: stage
            anchors.fill: parent
        }
    }

    QtObject {
        id: barStub
        property bool openOnHover: true
        property real scrollArrowWidth: 40
        property int buttonIconSize: 16
    }

    Component {
        id: arrowComponent
        CategoryScrollArrow {
            bar: barStub
            scrollable: true
            height: 40
            pageAction: () => testCase.pages = testCase.pages.concat([Date.now()])
        }
    }

    function test_aRestingCursorPagesAfterTheDwell() {
        pages = []
        const arrow = createTemporaryObject(arrowComponent, stage)
        waitForRendering(arrow)
        // Before the move: the dwell cannot start earlier.
        const entered = Date.now()
        mouseMove(arrow, arrow.width / 2, arrow.height / 2)
        tryVerify(() => pages.length === 1, arrow.pageDwell + 1000, "a page")
        verify(pages[0] - entered >= arrow.pageDwell, "after the dwell: " + (pages[0] - entered) + " ms")
        tryVerify(() => pages.length === 2, arrow.pageRepeat + arrow.pageDwell + 1000, "a second page")
        verify(pages[1] - pages[0] >= arrow.pageRepeat, "after the repeat: " + (pages[1] - pages[0]) + " ms")
        mouseMove(stage, 190, 90)
    }
}
