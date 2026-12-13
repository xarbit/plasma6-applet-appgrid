/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    The panel button: Plasma's panel keyboard navigation focuses the button's
    root item, so the keys that open the launcher must work there, and a
    screen reader must be able to press it.
*/

import QtQuick
import QtTest
import org.kde.plasma.core as PlasmaCore

import "../../package/contents/ui/widgets"

TestCase {
    id: testCase
    name: "CompactRepresentationBase"
    width: 100
    height: 50
    when: windowShown

    Component {
        id: buttonComponent
        CompactRepresentationBase {
            width: 40
            height: 40
            formFactor: PlasmaCore.Types.Horizontal
            title: "AppGrid"
            iconSource: "start-here-kde"
        }
    }

    SignalSpy { id: activatedSpy; signalName: "activated" }

    function test_theFocusedButtonOpensByKeyboard_data() {
        return [{ tag: "space", key: Qt.Key_Space }, { tag: "return", key: Qt.Key_Return },
                { tag: "enter", key: Qt.Key_Enter }, { tag: "select", key: Qt.Key_Select }]
    }
    function test_theFocusedButtonOpensByKeyboard(data) {
        const button = createTemporaryObject(buttonComponent, testCase)
        activatedSpy.target = button
        activatedSpy.clear()
        button.forceActiveFocus()
        verify(button.activeFocus)
        keyClick(data.key)
        compare(activatedSpy.count, 1)
    }

    function test_aScreenReaderCanPressIt() {
        const button = createTemporaryObject(buttonComponent, testCase)
        compare(button.Accessible.role, Accessible.Button)
        compare(button.Accessible.name, "AppGrid")
        activatedSpy.target = button
        activatedSpy.clear()
        button.Accessible.pressAction()
        compare(activatedSpy.count, 1)
    }
}
