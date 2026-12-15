/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Coverage for KeyboardShortcuts.qml's favourites reorder: it moves the
    highlighted entry in the grouped favourites model the grid shows, and
    does nothing for sorted favourites or outside the favourites view.
*/

import QtQuick
import QtTest

TestCase {
    id: testCase
    name: "KeyboardShortcuts"
    when: windowShown

    ListModel {
        id: groupedStub
        property var moves: []
        ListElement { name: "a" }
        ListElement { name: "b" }
        ListElement { name: "c" }
        function moveEntry(from, to) {
            moves.push(from + ">" + to)
            move(from, to, 1)
            return true
        }
    }

    GridView {
        id: grid
        width: 300
        height: 100
        cellWidth: 100
        cellHeight: 100
        model: groupedStub
        delegate: Item { width: 100; height: 100 }
        property bool favoritesActive: true
        property bool groupEditable: true
        property var groupedModel: groupedStub
        property int effectiveColumns: 3
        property bool multiSelectActive: false
        property var selection: selectionStub
        property var calls: []
        function removeSelectedFromFavorites() { calls = calls.concat(["remove"]) }
        function toggleFavoritesForSelectionOrCurrent() { calls = calls.concat(["toggle"]) }
    }

    QtObject {
        id: selectionStub
        property int selectionCount: 0
        property int virtualIndex: -1
        property int selectAllCalls: 0
        function selectAllVisible() { selectAllCalls++ }
    }

    TextInput { id: field }

    function make(sorted) {
        var c = Qt.createComponent("../../package/contents/ui/controllers/KeyboardShortcuts.qml")
        verify(c.status === Component.Ready, "load error: " + c.errorString())
        return createTemporaryObject(c, testCase, { grid: grid, sortFavoritesAlphabetically: sorted })
    }

    // The reorder keys are window shortcuts: with the focus in the search
    // field they must not move a favourite (Ctrl+Shift+Left selects a word
    // there) - review 2026-12-14, E2-DS.
    function test_reorderKeysNeedTheGridsFocus() {
        var s = make(false)
        grid.currentIndex = 1
        field.forceActiveFocus()
        for (const name of ["reorderRight", "reorderLeft"])
            verify(!findChild(s, name).enabled, name + " off while the field has focus")
        grid.forceActiveFocus()
        for (const name of ["reorderRight", "reorderLeft"])
            verify(findChild(s, name).enabled, name + " on while the grid has focus")
    }

    // Up and Down too, and each only where a row lies that way (review
    // 2026-12-14 second round, E4-DS: two of the four were tested).
    function test_upAndDownNeedARowThatWay() {
        var s = make(false)
        grid.forceActiveFocus()
        grid.currentIndex = 1
        verify(!findChild(s, "reorderUp").enabled, "no row above the first")
        verify(!findChild(s, "reorderDown").enabled, "no row below a three-wide grid of three")
        field.forceActiveFocus()
        verify(!findChild(s, "reorderUp").enabled && !findChild(s, "reorderDown").enabled)
    }

    // Ctrl+A selects all, Delete removes the selected favourites, Ctrl+D
    // toggles the favourite - with the grid focused, and only then (E4-DS:
    // untested).
    function test_selectionKeys() {
        make(false)
        grid.multiSelectActive = true
        field.forceActiveFocus()
        keyClick(Qt.Key_A, Qt.ControlModifier)
        compare(selectionStub.selectAllCalls, 0, "not from the search field")
        grid.forceActiveFocus()
        keyClick(Qt.Key_A, Qt.ControlModifier)
        compare(selectionStub.selectAllCalls, 1)

        keyClick(Qt.Key_Delete)
        compare(grid.calls, [], "Delete needs a selection")
        selectionStub.selectionCount = 2
        keyClick(Qt.Key_Delete)
        compare(grid.calls, ["remove"])

        selectionStub.selectionCount = 0
        keyClick(Qt.Key_D, Qt.ControlModifier)
        compare(grid.calls, ["remove"], "Ctrl+D needs a selection or a highlighted app")
        selectionStub.virtualIndex = 0
        keyClick(Qt.Key_D, Qt.ControlModifier)
        compare(grid.calls, ["remove", "toggle"])
    }

    function init() {
        grid.calls = []
        grid.multiSelectActive = false
        selectionStub.selectionCount = 0
        selectionStub.virtualIndex = -1
        selectionStub.selectAllCalls = 0
        groupedStub.moves = []
        grid.favoritesActive = true
        grid.groupEditable = true
        grid.currentIndex = 0
    }

    function test_reorderMovesInTheGroupedModel() {
        var s = make(false)
        verify(s.reorderTo(1))
        compare(groupedStub.moves.join(","), "0>1")
        compare(grid.currentIndex, 1)
        compare(groupedStub.get(1).name, "a")
    }

    function test_noReorderWhenSorted() {
        var s = make(true)
        verify(!s.reorderTo(1))
        compare(groupedStub.moves.length, 0)
    }

    function test_noReorderOutsideFavoritesOrReadOnly() {
        var s = make(false)
        grid.favoritesActive = false
        verify(!s.reorderTo(1))
        grid.favoritesActive = true
        grid.groupEditable = false
        verify(!s.reorderTo(1))
        compare(groupedStub.moves.length, 0)
    }

    function test_outOfRangeTarget() {
        var s = make(false)
        verify(!s.reorderTo(5))
        verify(!s.reorderTo(0))
        compare(groupedStub.moves.length, 0)
    }
}
