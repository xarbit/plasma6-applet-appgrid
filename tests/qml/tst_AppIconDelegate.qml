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
        // The label itself is js/installsource.js's (tst_InstallSource).
        verify(make("Flatpak")._tooltipText().indexOf("Source: Flatpak") >= 0)
        verify(make("System")._tooltipText().indexOf("Source: System") >= 0)
    }

    // The cell under the keyboard cursor says it has the focus: a screen
    // reader follows the cursor through the grid, where it heard nothing -
    // the grid had the focus, never a cell (review 2026-12-15, F28-SO).
    function test_theCursorsCellHasTheFocus() {
        const cell = make("")
        verify(!cell.Accessible.focused)
        cell.keyboardCurrent = true
        verify(cell.Accessible.focused)
    }

    // What a screen reader says of a tile: its name, and whether it is new
    // or selected, each as a whole sentence (review 2026-12-15, F34-SO).
    function test_theAccessibleNameSaysNewAndSelected() {
        const cell = make("")
        compare(cell.Accessible.name, "Kate")
        cell.isNew = true
        compare(cell.Accessible.name, "Kate, new")
        cell.selected = true
        compare(cell.Accessible.name, "Kate, new, selected")
        cell.isNew = false
        compare(cell.Accessible.name, "Kate, selected")
    }

    // Ctrl+D's answer reaches the cell of the app, and no other - a folder
    // tile has no app.
    SignalSpy { id: bounced; signalName: "bounceRequested" }
    function test_onlyTheAppsCellBounces() {
        const cell = make("")
        cell.parent = testCase.parent // only cells that show bounce
        cell.storageId = "kate"
        bounced.target = cell
        bounced.clear()
        cell.cellStyle.bounce(["dolphin"])
        compare(bounced.count, 0)
        cell.cellStyle.bounce(["dolphin", "kate"])
        compare(bounced.count, 1)
        cell.storageId = ""
        cell.cellStyle.bounce([""])
        compare(bounced.count, 1)
    }
}
