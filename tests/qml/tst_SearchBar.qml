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
        compare(bar.field.placeholderText, "Search apps or type ? for commands", "the default")
        bar.placeholder = "Find something"
        compare(bar.field.placeholderText, "Find something", "the user's own")
        bar.placeholder = ""
        compare(bar.field.placeholderText, "Search apps or type ? for commands", "cleared: the default again")
    }

    // The text stops before the clear button while it shows (review
    // 2026-12-13, F22-DS).
    function test_theTextLeavesRoomForTheClearButton() {
        const bar = createTemporaryObject(barComponent, testCase.parent, { width: 300, clearButtonEnabled: true })
        const empty = bar.field.rightPadding
        bar.field.text = "kate"
        verify(bar.field.rightPadding > empty + 10, bar.field.rightPadding + " vs " + empty)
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
}
