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

    property int pages: 0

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
            pageAction: () => ++testCase.pages
        }
    }

    function test_aRestingCursorPagesAfterTheDwell() {
        pages = 0
        const arrow = createTemporaryObject(arrowComponent, stage)
        waitForRendering(arrow)
        mouseMove(arrow, arrow.width / 2, arrow.height / 2)
        tryVerify(() => arrow.hovered)
        const hovered = Date.now()
        tryCompare(testCase, "pages", 1, arrow.pageDwell + 1000)
        const first = Date.now()
        verify(first - hovered >= arrow.pageDwell - 20, "after the dwell: " + (first - hovered) + " ms")
        tryCompare(testCase, "pages", 2, arrow.pageRepeat + arrow.pageDwell + 1000)
        verify(Date.now() - first >= arrow.pageRepeat, "again after the repeat: " + (Date.now() - first) + " ms")
        mouseMove(stage, 190, 90)
    }
}
