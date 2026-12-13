/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    The By Category view: Enter launches only from a cursor that is shown -
    the view holding focus - not from one a category pick in the bar moved
    while focus stayed in the search field (port of main 2a471f8).
*/

import QtQuick
import QtTest

TestCase {
    id: testCase
    name: "CategoryGridView"
    when: windowShown
    width: 400
    height: 400

    TextInput { id: field }

    function test_anUnseenCursorLaunchesNothing() {
        const c = Qt.createComponent("../../package/contents/ui/views/CategoryGridView.qml")
        verify(c.status === Component.Ready, c.errorString())
        const v = createTemporaryObject(c, testCase.parent, { hoverAnimation: 0, shadowEnabled: false, width: 400, height: 400 })
        verify(v)
        const launched = createTemporaryQmlObject("import QtTest; SignalSpy { signalName: \"launched\" }", testCase)
        launched.target = v
        v.flatApps = [{ proxyIndex: 7 }]
        v.currentIndex = 0
        field.forceActiveFocus()
        v.activateCurrent()
        compare(launched.count, 0, "focus in the field: nothing launches")
        v.forceActiveFocus()
        v.currentIndex = 0
        v.activateCurrent()
        compare(launched.count, 1)
        compare(launched.signalArguments[0][0], 7)
    }
}
