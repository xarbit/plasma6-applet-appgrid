/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    The favourites reorder keys are window shortcuts: with the focus in the
    search field they must not move a favourite (Ctrl+Shift+Left selects a
    word there). Port of main 682d017.
*/

import QtQuick
import QtTest

TestCase {
    id: testCase
    name: "KeyboardShortcuts"
    when: windowShown

    ListModel {
        id: favorites
        ListElement { name: "a" }
        ListElement { name: "b" }
        ListElement { name: "c" }
        function moveRow(from, to) { move(from, to, 1) }
    }

    GridView {
        id: grid
        width: 300
        height: 100
        cellWidth: 100
        cellHeight: 100
        model: favorites
        delegate: Item { width: 100; height: 100 }
        property bool favoritesActive: true
        property var sharedFavoritesModel: favorites
        property int effectiveColumns: 3
        property bool multiSelectActive: false
        property int selectionCount: 0
        function selectAllVisible() {}
        function removeSelectedFromFavorites() {}
    }

    TextInput { id: field }

    function test_reorderKeysNeedTheGridsFocus() {
        const c = Qt.createComponent("../../package/contents/ui/controllers/KeyboardShortcuts.qml")
        verify(c.status === Component.Ready, c.errorString())
        const s = createTemporaryObject(c, testCase, { gridView: grid, sortFavoritesAlphabetically: false })
        grid.currentIndex = 1
        field.forceActiveFocus()
        for (const name of ["reorderRight", "reorderLeft"])
            verify(!findChild(s, name).enabled, name + " off while the field has focus")
        grid.forceActiveFocus()
        for (const name of ["reorderRight", "reorderLeft"])
            verify(findChild(s, name).enabled, name + " on while the grid has focus")
    }
}
