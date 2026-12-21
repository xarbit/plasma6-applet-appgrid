/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    A settings page's preview: full at the top, smaller and held there as the
    page scrolls, over the settings without letting a click through; a
    control reached by Tab is not left under it.
*/

import QtQuick
import QtQuick.Controls as QQC2
import QtTest

import "../../package/contents/ui/config"

TestCase {
    id: testCase
    name: "PreviewPage"
    when: windowShown
    width: 500
    height: 400

    Component {
        id: pageComponent
        PreviewPage {
            id: page
            property int pressed: 0
            width: 500
            height: 400
            compactHeight: 80
            preview: Rectangle {
                objectName: "drawn"
                anchors.fill: parent
                implicitHeight: 200
            }
            Repeater {
                model: 30
                delegate: QQC2.Button {
                    required property int index
                    objectName: "button" + index
                    text: "Button " + index
                    onClicked: page.pressed++
                }
            }
        }
    }

    function make() {
        const page = createTemporaryObject(pageComponent, testCase.parent)
        verify(page)
        const flick = findChild(page, "pageFlickable")
        tryVerify(() => flick.contentHeight > 800)
        return { page: page, flick: flick, drawn: findChild(page, "drawn"), pinned: findChild(page, "pinnedPreview") }
    }

    function test_itGetsSmallerAndStays() {
        const t = make()
        compare(t.drawn.height, 200)
        const full = t.pinned.height
        // The title goes first, the preview still whole.
        t.flick.contentY = 10
        compare(t.drawn.height, 200)
        compare(t.pinned.height, full - 10)
        t.flick.contentY = 700
        fuzzyCompare(t.drawn.height, 80, 0.5)
        const held = t.pinned.height
        t.flick.contentY = 900
        compare(t.pinned.height, held, "no smaller than that")
        t.flick.contentY = 0
        compare(t.drawn.height, 200)
    }

    function test_nothingIsPressedThroughIt() {
        const t = make()
        t.flick.contentY = 500
        mouseClick(t.pinned, 60, t.pinned.height / 2)
        compare(t.page.pressed, 0)
        // The wheel over it scrolls the page.
        const at = t.flick.contentY
        mouseWheel(t.pinned, 60, t.pinned.height / 2, 0, -240)
        tryVerify(() => t.flick.contentY > at)
    }

    // By Tab down and back up: always whole, below the preview.
    function test_theFocusComesOutFromUnderIt() {
        const t = make()
        const seen = button => {
            const y = button.mapToItem(t.page, 0, 0).y
            return y >= t.page.pinnedHeight && y + button.height <= t.page.height
        }
        findChild(t.page, "button0").forceActiveFocus(Qt.TabFocusReason)
        for (let i = 1; i < 25; ++i) {
            keyClick(Qt.Key_Tab)
            const button = findChild(t.page, "button" + i)
            verify(button.activeFocus)
            verify(seen(button), "down to " + i)
        }
        for (let i = 23; i >= 0; --i) {
            keyClick(Qt.Key_Backtab)
            verify(seen(findChild(t.page, "button" + i)), "up to " + i)
        }
    }

    // What is scrolled away is gone: it showed above the page, over the
    // window's title of it (owner, 2026-12-21).
    function test_nothingShowsAboveThePage() {
        const holder = createTemporaryQmlObject("import QtQuick; Rectangle { width: 500; height: 460; color: \"white\" }", testCase.parent)
        const page = createTemporaryObject(pageComponent, holder, { y: 60 })
        const flick = findChild(page, "pageFlickable")
        tryVerify(() => flick.contentHeight > 800)
        flick.contentY = 500
        waitForRendering(holder)
        const picture = grabImage(holder)
        for (let y = 2; y < 58; y += 4) {
            for (let x = 4; x < 480; x += 8)
                compare(picture.pixel(x, y), Qt.color("white"), x + "," + y)
        }
    }

    // A click on a control half out of view is a click: the page stays.
    function test_aClickAtTheEdgeCounts() {
        const t = make()
        const button = findChild(t.page, "button9")
        const y = button.mapToItem(t.flick.contentItem, 0, 0).y
        t.flick.contentY = y + button.height / 2 - t.flick.height
        const at = t.flick.contentY
        mouseClick(button, 10, 4)
        compare(t.page.pressed, 1)
        fuzzyCompare(t.flick.contentY, at, 1)
    }

    // A finger on the preview scrolls the page as one below it does.
    function test_aFingerOnItScrolls() {
        const t = make()
        const finger = touchEvent(t.page)
        finger.press(0, t.page, 200, 180).commit()
        for (let y = 170; y >= 60; y -= 10)
            finger.move(0, t.page, 200, y).commit()
        finger.release(0, t.page, 200, 60).commit()
        verify(t.flick.contentY > 50, "scrolled: " + t.flick.contentY)
        compare(t.page.pressed, 0)
    }

    // Shorter than its page: nothing scrolls, the preview is whole.
    function test_inASmallWindowItLeavesRoom() {
        const t = make()
        t.page.height = 150
        t.flick.contentY = 700
        verify(t.pinned.height < 150 * 0.7, "room for a setting: " + t.pinned.height)
    }
}
