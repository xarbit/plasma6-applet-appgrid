/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Coverage for CompactRepresentation.qml, the panel button: Plasma's panel
    keyboard navigation focuses the button's root item, so the keys that
    open the launcher must work there (review 2026-12-13, F21-GLM).
*/

import QtQuick
import QtTest
import org.kde.plasma.core as PlasmaCore

import "../../package/contents/ui/widgets"

TestCase {
    id: testCase
    name: "CompactRepresentation"
    width: 100
    height: 50
    when: windowShown

    QtObject {
        id: configStub
        property string icon: "start-here-kde"
        property bool useCustomButtonImage: false
        property url customButtonImage: ""
        property string menuLabel: ""
    }

    Component {
        id: buttonComponent
        CompactRepresentation {
            width: 40
            height: 40
            formFactor: PlasmaCore.Types.Horizontal
            title: "AppGrid"
            configuration: configStub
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
        verify(button.activeFocus, "the root takes the focus Plasma gives it")
        keyClick(data.key)
        compare(activatedSpy.count, 1)
    }

    // The label can be set over D-Bus by any process of the user: text, never
    // markup (review 2026-12-14, D3-GLM).
    function test_theLabelIsPlainText() {
        configStub.menuLabel = "<b>Apps</b>"
        const button = createTemporaryObject(buttonComponent, testCase)
        const format = findChild(button, "buttonLabel").textFormat
        // Reset before the check: a failure left the shared stub dirty
        // for the tests after it (review 2026-12-15, F34-SO).
        configStub.menuLabel = ""
        compare(format, Text.PlainText)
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
