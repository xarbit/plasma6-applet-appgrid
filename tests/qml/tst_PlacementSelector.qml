/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    The placement buttons say which action they place, for a screen reader:
    each row's said only "Bar", "Menu" or "Off" (review 2026-12-14 second
    round, F14-DS).
*/

import QtQuick
import QtTest

TestCase {
    id: testCase
    name: "PlacementSelector"

    function buttons(selector) {
        const out = []
        for (let i = 0; i < selector.children.length; ++i) {
            const child = selector.children[i]
            if (child.Accessible.role === Accessible.RadioButton)
                out.push(child)
        }
        return out
    }

    function test_theButtonsNameTheirAction() {
        const c = Qt.createComponent("../../package/contents/ui/config/PlacementSelector.qml")
        verify(c.status === Component.Ready, c.errorString())
        const selector = createTemporaryObject(c, testCase, { current: "bar", subject: "Power" })
        const names = buttons(selector).map(b => b.Accessible.name)
        compare(names, ["Power: Bar", "Power: Menu", "Power: Off"])
        selector.subject = ""
        compare(buttons(selector)[0].Accessible.name, "Bar")
    }
}
