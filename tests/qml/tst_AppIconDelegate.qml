/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    An app tile's tooltip names where it was installed from: the source key
    shown as a label (review 2026-12-13, A5-DS).
*/

import QtQuick
import QtTest

TestCase {
    id: testCase
    name: "AppIconDelegate"
    when: windowShown

    function make(source) {
        const cs = Qt.createComponent("../../package/contents/ui/controllers/CellStyle.qml")
        verify(cs.status === Component.Ready, cs.errorString())
        const style = cs.createObject(testCase)
        verify(style, "CellStyle")
        const c = Qt.createComponent("../../package/contents/ui/widgets/AppIconDelegate.qml")
        verify(c.status === Component.Ready, c.errorString())
        return createTemporaryObject(c, testCase, { cellStyle: style, appName: "Kate", installSource: source })
    }

    function test_theSourceIsShownAsALabel() {
        compare(make("System")._sourceLabel("System"), "System")
        compare(make("Web App")._sourceLabel("Web App"), "Web App")
        compare(make("Flatpak")._sourceLabel("Flatpak"), "Flatpak")
        verify(make("Flatpak")._tooltipText().indexOf("Source: Flatpak") >= 0)
    }
}
