/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Coverage for SearchBar.qml: the empty field shows the text the user set
    (#212), or the default where none is set.
*/

import QtQuick
import QtTest

import "../../package/contents/ui/widgets"

TestCase {
    id: testCase
    name: "SearchBar"
    width: 400
    height: 100

    Component {
        id: barComponent
        SearchBar { fontScale: 1 }
    }

    function test_placeholder() {
        const bar = createTemporaryObject(barComponent, testCase)
        compare(bar.field.placeholderText, "Search apps, or t: to run a command", "the default")
        compare(bar.field.Accessible.name, "Search apps, or t: to run a command", "and said so")
        bar.placeholder = "Find something"
        compare(bar.field.placeholderText, "Find something", "the user's own")
        compare(bar.field.Accessible.name, "Find something", "a screen reader says the same")
        bar.placeholder = ""
        compare(bar.field.placeholderText, "Search apps, or t: to run a command", "cleared: the default again")
    }

    // The text stops before the clear button while it shows.
    function test_theTextLeavesRoomForTheClearButton() {
        const bar = createTemporaryObject(barComponent, testCase.parent, { width: 300, clearButtonEnabled: true })
        const empty = bar.field.rightPadding
        bar.field.text = "kate"
        verify(bar.field.rightPadding > empty + 10, bar.field.rightPadding + " vs " + empty)
    }

    // Right to left the clear button is on the left (its anchor mirrors):
    // the room for it is too, or the text ran under it (review 2026-12-15,
    // F23-SO).
    Component {
        id: mirroredBar
        SearchBar {
            fontScale: 1
            LayoutMirroring.enabled: true
            LayoutMirroring.childrenInherit: true
        }
    }
    // A mirrored layout right-aligns even Latin text: the ghost, placed after
    // the text's left end, landed inside it. No completion where the text
    // does not grow to the right (review of stage 3, 2026-12-16).
    function test_noCompletionWhereTheTextIsRightAligned() {
        const bar = createTemporaryObject(mirroredBar, testCase.parent, { width: 300 })
        bar.field.text = "fire"
        bar.completion = "fox"
        verify(!bar.acceptCompletion())
        compare(bar.field.text, "fire")
    }

    // Right-to-left text in a left-to-right layout aligns right too.
    function test_noCompletionForRightToLeftText() {
        const bar = createTemporaryObject(barComponent, testCase.parent, { width: 300 })
        bar.field.text = "\u05D4\u05D2"
        bar.completion = "\u05D3"
        verify(!bar.acceptCompletion())
        bar.field.text = "fire"
        bar.completion = "fox"
        verify(bar.acceptCompletion(), "left to right it is offered")
    }

    // Typed past the field's end, the ghost has no room: Tab adds nothing
    // unseen (review 2026-12-22, F2-12).
    function test_noUnseenCompletionIsTaken() {
        const bar = createTemporaryObject(barComponent, testCase.parent, { width: 120 })
        bar.field.text = "a long query typed past the end of the field"
        bar.completion = "s"
        verify(!bar.acceptCompletion())
        compare(bar.field.text, "a long query typed past the end of the field")
        bar.field.text = "fi"
        bar.completion = "refox"
        verify(bar.acceptCompletion(), "with room it is offered")
    }

    function test_rightToLeftTheRoomIsOnTheLeft() {
        const bar = createTemporaryObject(mirroredBar, testCase.parent, { width: 300, clearButtonEnabled: true })
        const empty = bar.field.leftPadding
        bar.field.text = "kate"
        verify(bar.field.leftPadding > empty + 10, bar.field.leftPadding + " vs " + empty)
    }

    // Tab and Right at the end take the ghosted completion; Tab without one
    // goes on to the owner; clear() empties (review 2026-12-13, F28-GLM).
    SignalSpy { id: tabSpy; signalName: "tabPressed" }
    function test_completionAndTab() {
        const bar = createTemporaryObject(barComponent, testCase.parent, { width: 300 })
        tabSpy.target = bar
        tabSpy.clear()
        bar.field.forceActiveFocus()
        bar.field.text = "fire"
        bar.completion = "fox"
        keyClick(Qt.Key_Tab)
        compare(bar.field.text, "firefox")
        compare(tabSpy.count, 0, "taken by the completion")
        bar.completion = ""
        keyClick(Qt.Key_Tab)
        compare(tabSpy.count, 1, "no completion: Tab goes on")
        bar.field.text = "kon"
        bar.completion = "sole"
        bar.field.cursorPosition = 1
        keyClick(Qt.Key_Right)
        compare(bar.field.text, "kon", "Right mid-text moves the cursor only")
        bar.field.cursorPosition = 3
        keyClick(Qt.Key_Right)
        compare(bar.field.text, "konsole")
        bar.clear()
        compare(bar.field.text, "")
    }

    // Home and End move the cursor in the text, Shift with them selects -
    // unless there are results to walk, unmodified (review 2026-12-15,
    // F21-SO; the open hand test: a search that finds nothing, Home, End).
    SignalSpy { id: homeSpy; signalName: "home" }
    SignalSpy { id: endSpy; signalName: "end" }
    function test_homeAndEndAreTheTextsWithoutResults() {
        const bar = createTemporaryObject(barComponent, testCase.parent, { width: 300 })
        homeSpy.target = bar
        endSpy.target = bar
        homeSpy.clear()
        endSpy.clear()
        bar.field.forceActiveFocus()
        bar.field.text = "nothing found"
        bar.field.cursorPosition = 4
        keyClick(Qt.Key_Home)
        compare(bar.field.cursorPosition, 0, "Home moves the cursor")
        keyClick(Qt.Key_End)
        compare(bar.field.cursorPosition, bar.field.text.length, "End moves the cursor")
        keyClick(Qt.Key_Home, Qt.ShiftModifier)
        compare(bar.field.selectedText, "nothing found", "Shift+Home selects")
        compare(homeSpy.count + endSpy.count, 0, "nothing for the results")

        bar.navigatesResults = true
        bar.field.cursorPosition = 4
        keyClick(Qt.Key_End)
        compare(endSpy.count, 1, "with results: End goes to the last")
        compare(bar.field.cursorPosition, 4, "and leaves the cursor")
        keyClick(Qt.Key_Home, Qt.ShiftModifier)
        compare(homeSpy.count, 0, "Shift+Home still selects text")
    }
}
