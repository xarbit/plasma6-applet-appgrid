/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    A sideways swipe between pages: a finger or a touchpad moving left to
    right takes the grid along and, past a fifth of the width or fast
    enough, goes back (out of a folder, to the tab before); right to left
    goes forward (the tab after). Short of that it springs back, and where
    there is nowhere to go the grid does not move. Up-and-down swipes still
    scroll the grid.
*/

import QtQuick
import QtQuick.Window
import QtTest
import org.kde.kirigami as Kirigami

import "../../package/contents/ui/widgets"

TestCase {
    id: testCase
    name: "PageSwipe"
    when: windowShown

    Window {
        width: 400
        height: 400
        visible: true
        Item {
            id: stage
            anchors.fill: parent
        }
    }

    Component {
        id: sceneComponent
        Item {
            id: scene
            anchors.fill: parent
            property alias swipe: swipe
            property alias grid: grid
            property int backs: 0
            property int forwards: 0
            PageSwipe {
                id: swipe
                anchors.fill: parent
                canGoBack: true
                onBackRequested: scene.backs++
                onForwardRequested: scene.forwards++
            }
            GridView {
                id: grid
                anchors.fill: parent
                cellWidth: 100
                cellHeight: 100
                model: 60
                delegate: Rectangle { width: 100; height: 100; color: "gray"; border.width: 1 }
                transform: Translate { x: swipe.offset }
                // As the app grids have it.
                Kirigami.WheelHandler {
                    target: grid
                    onWheel: wheel => wheel.accepted = swipe.takeWheel(wheel.pixelDelta, wheel.angleDelta)
                }
            }
        }
    }

    function make(props) {
        const scene = createTemporaryObject(sceneComponent, stage, props || {})
        waitForRendering(scene)
        return scene
    }

    // A finger, in the scene's coordinates: the grid moves under it.
    function drag(scene, x0, y0, x1, y1, steps, stepWait) {
        const seq = touchEvent(scene)
        seq.press(0, scene, x0, y0).commit()
        for (let i = 1; i <= steps; ++i) {
            seq.move(0, scene, x0 + (x1 - x0) * i / steps, y0 + (y1 - y0) * i / steps).commit()
            wait(stepWait)
        }
        return seq
    }

    function test_aLongSwipeGoesBackAndTheGridFollows() {
        const scene = make()
        const seq = drag(scene, 50, 200, 250, 205, 10, 20)
        verify(scene.swipe.offset > 150, "the grid follows the finger: " + scene.swipe.offset)
        seq.release(0, scene, 250, 205).commit()
        tryCompare(scene, "backs", 1, 2000)
        tryCompare(scene.swipe, "offset", 0)
    }

    function test_aShortSlowSwipeSpringsBack() {
        const scene = make()
        const seq = drag(scene, 50, 200, 110, 200, 10, 40)
        verify(scene.swipe.offset > 0)
        seq.release(0, scene, 110, 200).commit()
        tryCompare(scene.swipe, "offset", 0, 2000)
        compare(scene.backs, 0)
    }

    // Past a fifth of the width (commitFraction), slowly, is enough; the
    // level above then comes in from the left and settles in place.
    function test_aSlowSwipePastAFifthGoesBackAndTheLevelAboveComesIn() {
        const scene = make()
        const seq = drag(scene, 50, 200, 150, 200, 10, 40)
        seq.release(0, scene, 150, 200).commit()
        tryCompare(scene, "backs", 1, 2000)
        verify(scene.swipe.offset <= 0, "comes in from the left: " + scene.swipe.offset)
        tryCompare(scene.swipe, "offset", 0, 2000)
        compare(scene.swipe.progress, 0)
    }

    function test_theOtherWayDoesNothing() {
        const scene = make()
        const seq = drag(scene, 300, 200, 50, 200, 10, 20)
        compare(scene.swipe.offset, 0)
        seq.release(0, scene, 50, 200).commit()
        wait(400)
        compare(scene.backs, 0)
    }

    function test_anUpAndDownSwipeScrolls() {
        const scene = make()
        const seq = drag(scene, 200, 350, 205, 50, 12, 10)
        seq.release(0, scene, 205, 50).commit()
        verify(scene.grid.contentY > 100, "the grid scrolled")
        compare(scene.swipe.offset, 0)
        wait(400)
        compare(scene.backs, 0)
    }

    function test_nowhereToGoBack() {
        const scene = make()
        scene.swipe.canGoBack = false
        const seq = drag(scene, 50, 200, 300, 200, 10, 20)
        compare(scene.swipe.offset, 0)
        seq.release(0, scene, 300, 200).commit()
        wait(400)
        compare(scene.backs, 0)
    }

    // At the top level, the tab after: right to left pages forward, and the
    // new page comes in from the right (QA 2026-12-15).
    function test_theOtherWayPagesForward() {
        const scene = make()
        scene.swipe.canGoBack = false
        scene.swipe.canGoForward = true
        const seq = drag(scene, 300, 200, 100, 200, 10, 20)
        verify(scene.swipe.offset < -150, "follows leftward: " + scene.swipe.offset)
        seq.release(0, scene, 100, 200).commit()
        tryCompare(scene, "forwards", 1, 2000)
        compare(scene.backs, 0)
        verify(scene.swipe.offset >= 0, "comes in from the right: " + scene.swipe.offset)
        tryCompare(scene.swipe, "offset", 0, 2000)
        // Nothing the other way.
        const back = drag(scene, 50, 200, 300, 200, 10, 20)
        compare(scene.swipe.offset, 0)
        back.release(0, scene, 300, 200).commit()
        wait(400)
        compare(scene.backs, 0)
    }

    // Both ways open: each goes its own.
    function test_bothWays() {
        const scene = make()
        scene.swipe.canGoForward = true
        let seq = drag(scene, 50, 200, 250, 200, 10, 20)
        seq.release(0, scene, 250, 200).commit()
        tryCompare(scene, "backs", 1, 2000)
        tryCompare(scene.swipe, "offset", 0, 2000)
        seq = drag(scene, 300, 200, 100, 200, 10, 20)
        seq.release(0, scene, 100, 200).commit()
        tryCompare(scene, "forwards", 1, 2000)
        compare(scene.backs, 1)
    }

    // A touchpad's scroll the other way pages forward.
    function test_aSidewaysScrollTheOtherWayPagesForward() {
        const scene = make()
        scene.swipe.canGoForward = true
        for (let i = 0; i < 10; ++i) {
            mouseWheel(scene, 200, 200, -40, 0)
            wait(10)
        }
        verify(scene.swipe.offset < -150, "follows the scroll: " + scene.swipe.offset)
        tryCompare(scene, "forwards", 1, 2000)
        compare(scene.backs, 0)
    }

    function test_rightToLeftIsMirrored() {
        const scene = make()
        scene.swipe.mirrored = true
        const seq = drag(scene, 350, 200, 150, 200, 10, 20)
        verify(scene.swipe.offset < -150, "follows leftward: " + scene.swipe.offset)
        seq.release(0, scene, 150, 200).commit()
        tryCompare(scene, "backs", 1, 2000)
    }

    // The touchpad: a sideways scroll, summed until it rests.
    function test_aSidewaysScrollGoesBack() {
        const scene = make()
        for (let i = 0; i < 10; ++i) {
            mouseWheel(scene, 200, 200, 40, 0)
            wait(10)
        }
        verify(scene.swipe.offset > 150, "follows the scroll: " + scene.swipe.offset)
        tryCompare(scene, "backs", 1, 2000)
        compare(scene.grid.contentY, 0, "and did not scroll")
    }

    // QA 2026-12-14, QA5: a touchpad swipe is never quite level. Once it
    // goes sideways, it stays sideways until it rests: a steeper event in
    // between neither stops the grid nor scrolls it, and the grid never
    // springs back mid-swipe.
    function test_aSidewaysScrollStaysSidewaysToTheEnd() {
        const scene = make()
        let last = 0
        for (let i = 0; i < 12; ++i) {
            // Every third event steeper than level.
            if (i % 3 === 2)
                mouseWheel(scene, 200, 200, 12, -30)
            else
                mouseWheel(scene, 200, 200, 30, 0)
            verify(scene.swipe.offset >= last, "never stops or goes back: " + scene.swipe.offset + " < " + last)
            last = scene.swipe.offset
            wait(10)
        }
        compare(scene.grid.contentY, 0, "and did not scroll")
        tryCompare(scene, "backs", 1, 2000)
    }

    // QA5: when the fingers lift, the touchpad sends a scroll that moves
    // nothing. The swipe settles at once, not after a pause.
    function test_liftingTheFingersSettlesAtOnce() {
        const scene = make()
        for (let i = 0; i < 6; ++i) {
            mouseWheel(scene, 200, 200, 40, 0)
            wait(10)
        }
        const before = scene.swipe.offset
        mouseWheel(scene, 200, 200, 0, 0)
        wait(80) // well before the 150 ms rest
        verify(scene.swipe.offset > before, "already settling: " + scene.swipe.offset + " <= " + before)
        tryCompare(scene, "backs", 1, 2000)
    }

    function test_anUpAndDownScrollStillScrolls() {
        const scene = make()
        for (let i = 0; i < 5; ++i)
            mouseWheel(scene.grid, 200, 200, 0, -120)
        tryVerify(() => scene.grid.contentY > 50)
        compare(scene.swipe.offset, 0)
        compare(scene.backs, 0)
    }
}
