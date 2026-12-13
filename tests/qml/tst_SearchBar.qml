/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    The search field leaves room for its clear button while it shows, so the
    text stops before it (port of main d61e3bf).
*/

import QtQuick
import QtTest

import "../../package/contents/ui/widgets"

TestCase {
    id: testCase
    name: "SearchBar"
    width: 400
    height: 100
    when: windowShown

    Component {
        id: barComponent
        SearchBar { fontScale: 1 }
    }

    function test_theTextLeavesRoomForTheClearButton() {
        const bar = createTemporaryObject(barComponent, testCase.parent, { width: 300, clearButtonEnabled: true })
        const empty = bar.field.rightPadding
        bar.field.text = "kate"
        verify(bar.field.rightPadding > empty + 10, bar.field.rightPadding + " vs " + empty)
    }
}
