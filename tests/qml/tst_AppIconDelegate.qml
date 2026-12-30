/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    An app tile: its tooltip names where it was installed from (the source
    key shown as a label) and keeps its text as it fades out; what a screen
    reader hears of it.
*/

import QtQuick
import QtQuick.Window
import QtTest
import org.kde.plasma.components as PlasmaComponents

TestCase {
    id: testCase
    name: "AppIconDelegate"
    when: windowShown

    Window {
        id: win
        width: 300
        height: 300
        visible: true
        Item {
            id: stage
            anchors.fill: parent
        }
    }

    function make(source) {
        const cs = Qt.createComponent("../../package/contents/ui/controllers/CellStyle.qml")
        verify(cs.status === Component.Ready, cs.errorString())
        const style = cs.createObject(testCase)
        verify(style, "CellStyle")
        const c = Qt.createComponent("../../package/contents/ui/widgets/AppIconDelegate.qml")
        verify(c.status === Component.Ready, c.errorString())
        return createTemporaryObject(c, testCase, { cellStyle: style, appName: "Kate", installSource: source })
    }

    // The pointer gone, the tooltip fades out with its text: emptied, it
    // faded out as an empty box (between the recents most often). Back
    // on a cell whose app changed meanwhile, it says the new one.
    function test_theTooltipKeepsItsTextAsItGoes() {
        const cell = make("")
        cell.parent = stage
        cell.width = 100
        cell.height = 100
        win.requestActivate()
        tryVerify(() => win.active)
        waitForRendering(cell)
        const popup = cell.PlasmaComponents.ToolTip.toolTip
        mouseMove(cell, 40, 40)
        mouseMove(cell, 50, 50)
        tryVerify(() => popup.visible, 5000, "the tooltip opened")
        verify(popup.text.indexOf("Kate") >= 0, popup.text)
        const shown = popup.text
        mouseMove(stage, stage.width - 1, stage.height - 1)
        tryVerify(() => !cell.toolTipShown, 1000, "left")
        compare(popup.text, shown, "the text stays as it fades out")
        tryVerify(() => !popup.visible, 5000, "faded out")
        cell.appName = "KWrite"
        mouseMove(cell, 40, 40)
        mouseMove(cell, 50, 50)
        tryVerify(() => popup.visible, 5000, "open again")
        verify(popup.text.indexOf("KWrite") >= 0, "the app's new name: " + popup.text)
        mouseMove(stage, stage.width - 1, stage.height - 1)
    }

    function test_theSourceIsShownAsALabel() {
        // The label itself is js/installsource.js's (tst_InstallSource).
        verify(make("Flatpak")._tooltipText().indexOf("Source: Flatpak") >= 0)
        verify(make("System")._tooltipText().indexOf("Source: System") >= 0)
    }

    // The cell under the keyboard cursor says it has the focus: a screen
    // reader follows the cursor through the grid, where it heard nothing -
    // the grid had the focus, never a cell.
    function test_theCursorsCellHasTheFocus() {
        const cell = make("")
        verify(!cell.Accessible.focused)
        cell.keyboardCurrent = true
        verify(cell.Accessible.focused)
    }

    // What a screen reader says of a tile: its name, and whether it is new
    // or selected, each as a whole sentence.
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
