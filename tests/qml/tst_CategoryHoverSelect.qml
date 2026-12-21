/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Coverage for CategoryHoverSelect.qml: a dwelled-on tab selects, a wheel
    scroll suppresses that until it settles and then selects the tab under
    the pointer once, and nothing selects while it is off.
*/

import QtQuick
import QtTest

import "../../package/contents/ui/controllers"

TestCase {
    id: testCase
    name: "CategoryHoverSelect"

    property string underPointer: ""

    Component {
        id: selectComponent
        CategoryHoverSelect {
            enabled: true
            tabUnderPointer: () => testCase.underPointer
        }
    }

    SignalSpy { id: selectSpy; signalName: "selectRequested" }

    function make(props) {
        var h = createTemporaryObject(selectComponent, testCase, props || {})
        selectSpy.target = h
        selectSpy.clear()
        underPointer = ""
        return h
    }

    function test_dwellSelects() {
        var h = make()
        h.enter("Games")
        tryCompare(selectSpy, "count", 1)
        compare(selectSpy.signalArguments[0][0], "Games")
    }

    function test_leavingCancelsTheDwell() {
        var h = make()
        h.enter("Games")
        h.leave("Games")
        // What decides it, not elapsed time: a loaded machine may not run
        // the timer within a wait (review 2026-12-15, E6-SO).
        verify(!h._dwellTimer.running)
        compare(h._activation.pending, "")
        compare(selectSpy.count, 0)
    }

    // Leaving the bar inside the wheel's grace window ends the scroll state
    // too (review 2026-12-14, E4-DS).
    function test_leavingEndsTheWheel() {
        var h = make()
        h.wheel()
        verify(h.wheelScrolling)
        h.crossBar(false)
        verify(!h.wheelScrolling)
    }

    function test_wheelSettlesOnTheTabUnderThePointer() {
        var h = make()
        h.wheel()
        verify(h.wheelScrolling, "the highlight drops while scrolling")
        h.enter("Office")
        wait(h.dwell * 4)
        compare(selectSpy.count, 0, "no dwell while the wheel scrolls")
        underPointer = "Office"
        tryCompare(h, "wheelScrolling", false, h.wheelGrace * 3)
        compare(selectSpy.count, 1)
        compare(selectSpy.signalArguments[0][0], "Office")
    }

    function test_offSelectsNothing() {
        var h = make({ enabled: false })
        h.enter("Games")
        h.wheel()
        verify(!h.wheelScrolling)
        wait(h.wheelGrace + 50)
        compare(selectSpy.count, 0)
    }

    // Switched off in the middle of a scroll, the tabs' highlight comes back
    // as the pointer leaves; off, a wheel starts nothing (review 2026-12-21,
    // E4).
    function test_switchedOffInTheMiddleOfAScroll() {
        const h = make()
        h.wheel()
        verify(h.wheelScrolling)
        h.enabled = false
        h.crossBar(false)
        verify(!h.wheelScrolling)
        h.wheel()
        verify(!h.wheelScrolling && !h._settleTimer.running)
    }
}
