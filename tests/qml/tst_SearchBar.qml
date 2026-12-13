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
}
