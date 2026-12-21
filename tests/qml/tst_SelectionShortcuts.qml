/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Ctrl+A and Ctrl+D, the same in both grids: only with the grid's focus,
    on the selection or else the highlighted app, and the apps toggled bounce.
*/

import QtQuick
import QtTest

import "../../package/contents/ui/controllers"

TestCase {
    id: testCase
    name: "SelectionShortcuts"
    when: windowShown
    width: 200
    height: 200

    property var toggled: []
    CellStyle { id: look }
    SignalSpy { id: bounces; target: look; signalName: "bounce" }
    FocusScope {
        id: testGrid
        property bool multiSelectActive: true
        property CellStyle cellStyle: look
        property var host: ({ favoritesManager: testCase.manager })
    }
    property var manager: ({ toggleAll: sids => { testCase.toggled = testCase.toggled.concat([sids.join()]); return sids } })
    TextInput { id: field }

    Component {
        id: selectionComponent
        GridSelection {
            active: true
            itemCount: 4
            gridSidAt: index => "app" + index
        }
    }
    Component { id: shortcutsComponent; SelectionShortcuts { grid: testGrid; count: 4 } }

    function make() {

        toggled = []
        bounces.clear()
        const selection = createTemporaryObject(selectionComponent, testCase)
        verify(createTemporaryObject(shortcutsComponent, testCase, { selection: selection }))
        return selection
    }

    function test_selectAllNeedsTheGridsFocus() {
        const selection = make()
        field.forceActiveFocus()
        keyClick(Qt.Key_A, Qt.ControlModifier)
        compare(selection.selectionCount, 0, "not from the search field")
        testGrid.forceActiveFocus()
        keyClick(Qt.Key_A, Qt.ControlModifier)
        compare(selection.selectionCount, 4)
    }

    function test_toggleFavorite() {
        const selection = make()
        testGrid.forceActiveFocus()
        keyClick(Qt.Key_D, Qt.ControlModifier)
        compare(toggled.length, 0, "nothing highlighted, nothing selected")
        selection.currentIndex = 2
        keyClick(Qt.Key_D, Qt.ControlModifier)
        compare(toggled, ["app2"])
        compare(bounces.count, 1)
        compare(bounces.signalArguments[0][0], ["app2"])
        // The selection goes before the highlighted one.
        keyClick(Qt.Key_A, Qt.ControlModifier)
        keyClick(Qt.Key_D, Qt.ControlModifier)
        compare(toggled[1], "app0,app1,app2,app3")
        compare(selection.selectionCount, 0)
        field.forceActiveFocus()
        keyClick(Qt.Key_D, Qt.ControlModifier)
        compare(toggled.length, 2, "not from the search field")
    }
}
