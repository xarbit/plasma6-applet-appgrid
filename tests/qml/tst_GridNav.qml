/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Coverage for gridnav.js — the keyboard-nav helpers shared by AppGridView and
    CategoryGridView. The two recents<->grid boundary landings carry the
    off-by-one math (lastRow, % columns, clamps) that used to be duplicated
    inline in both grids; this pins it across ragged / single-row /
    single-column / clamped grids. Also locks the arrowMoveWithSelection
    routing, which had no test.
*/

import QtQuick
import QtTest
import "../../package/contents/ui/js/gridnav.js" as GridNav

TestCase {
    name: "GridNav"

    // --- the recents are one row, maybe scrolled (#216) ---

    function test_recentsLandingTakesTheRecentShownAbove() {
        compare(GridNav.recentsLandingFromGrid(2, 12, 0), 2, "unscrolled")
        compare(GridNav.recentsLandingFromGrid(2, 12, 7), 9, "scrolled by seven")
        compare(GridNav.recentsLandingFromGrid(4, 3, 0), 2, "clamped to the last recent")
        verify(GridNav.recentsLandingFromGrid(2, 0, 0) < 0, "no recents: callers gate on recentCount")
    }

    function test_gridLandingTakesTheColumnShownBelow() {
        compare(GridNav.gridLandingFromRecents(3, 0, 6, 20), 3)
        compare(GridNav.gridLandingFromRecents(9, 7, 6, 20), 2, "scrolled by seven")
        compare(GridNav.gridLandingFromRecents(8, 0, 6, 20), 5, "past the grid's columns")
        compare(GridNav.gridLandingFromRecents(5, 0, 6, 3), 2, "clamped to a small grid")
        compare(GridNav.gridLandingFromRecents(2, 0, 6, 0), -1, "no grid: nothing to land on")
    }

    // --- arrowMoveWithSelection routing ---

    function test_arrowMovePlainWhenNoMultiSelect() {
        var moved = false
        GridNav.arrowMoveWithSelection(null, false, {},
            function() { moved = true }, function() { return 0 })
        verify(moved)
    }

    function test_arrowMoveDelegatesToSelectionWhenMultiSelect() {
        var extended = false
        var moved = false
        const stub = { extendOrMove: function(e, m, c) { extended = true } }
        GridNav.arrowMoveWithSelection(stub, true, {},
            function() { moved = true }, function() { return 0 })
        verify(extended)
        // The move is handed to selection.extendOrMove, not called directly.
        verify(!moved)
    }

    // With the search field below the grid (#221) Down leaves for it, and Up
    // stays at the top.
    function test_theFieldBelow_data() {
        const flat = { recentCount: 0, gridCount: 10, columns: 4 }
        const recents = { recentCount: 6, gridCount: 10, columns: 4 }
        const rows = { recentCount: 0, gridCount: 10, columns: 4, verticalTarget: (i, down) => down ? (i < 4 ? i + 4 : i) : (i > 3 ? i - 4 : -1) }
        return [
            { tag: "down a row", geo: flat, from: [-1, 1], key: Qt.Key_Down, to: [-1, 5], exit: false },
            { tag: "down from the last row", geo: flat, from: [-1, 9], key: Qt.Key_Down, exit: true },
            { tag: "down to a short last row", geo: flat, from: [-1, 7], key: Qt.Key_Down, to: [-1, 9], exit: false },
            { tag: "up at the top", geo: flat, from: [-1, 1], key: Qt.Key_Up, to: [-1, 1], exit: false },
            { tag: "up at the recents", geo: recents, from: [2, -1], key: Qt.Key_Up, to: [2, -1], exit: false },
            { tag: "up into the recents", geo: recents, from: [-1, 2], key: Qt.Key_Up, to: [2, -1], exit: false },
            { tag: "up with no cursor yet", geo: flat, from: [-1, -1], key: Qt.Key_Up, to: [-1, 0], exit: false },
            { tag: "down from recents alone", geo: { recentCount: 3, gridCount: 0, columns: 4 }, from: [1, -1], key: Qt.Key_Down, exit: true },
            { tag: "sections, down", geo: rows, from: [-1, 1], key: Qt.Key_Down, to: [-1, 5], exit: false },
            { tag: "sections, down from the last", geo: rows, from: [-1, 5], key: Qt.Key_Down, exit: true },
            { tag: "sections, up at the top", geo: rows, from: [-1, 1], key: Qt.Key_Up, to: [-1, 1], exit: false },
        ]
    }
    function test_theFieldBelow(data) {
        const next = GridNav.moveCursor({ recent: data.from[0], grid: data.from[1] }, data.key, Object.assign({ fieldBelow: true }, data.geo))
        compare(next.exit, data.exit)
        if (!data.exit) {
            compare(next.recent, data.to[0])
            compare(next.grid, data.to[1])
        }
    }

    // --- moveCursor: the one arrow-key rule of both grids ---

    // 6 recents in one row, 10 grid cells in 4 columns.
    readonly property var geo: ({ recentCount: 6, gridCount: 10, columns: 4, mirrored: false })
    function move(recent, grid, key, geometry) {
        const c = GridNav.moveCursor({ recent: recent, grid: grid }, key, geometry || geo)
        return c.exit ? "exit" : c.recent + "/" + c.grid
    }

    function test_cursorStartsOnTheFirstCell() {
        compare(move(-1, -1, Qt.Key_Down), "0/-1", "recents first")
        compare(move(-1, -1, Qt.Key_Right), "0/-1")
        compare(move(-1, -1, Qt.Key_Left, { recentCount: 0, gridCount: 3, columns: 4 }), "-1/0", "the grid without recents")
        compare(move(-1, -1, Qt.Key_Down, { recentCount: 0, gridCount: 0, columns: 4 }), "-1/-1", "nothing to land on")
        compare(move(-1, -1, Qt.Key_Up), "exit")
    }

    function test_upLeavesFromTheRecentsOrTheTopRow() {
        compare(move(2, -1, Qt.Key_Up), "exit", "the recents row")
        compare(move(5, -1, Qt.Key_Up), "exit", "every recent: they are one row")
        compare(move(-1, 1, Qt.Key_Up, { recentCount: 0, gridCount: 10, columns: 4 }), "exit", "the top grid row, no recents")
        compare(move(-1, 6, Qt.Key_Up), "-1/2")
    }

    function test_crossingRecentsAndGridKeepsTheColumnShown() {
        compare(move(-1, 1, Qt.Key_Up), "1/-1")
        compare(move(1, -1, Qt.Key_Down), "-1/1")
        compare(move(5, -1, Qt.Key_Down), "-1/3", "past the grid's columns: the last one")
        const scrolled = { recentCount: 12, gridCount: 10, columns: 4, mirrored: false, recentFirst: 7 }
        compare(move(-1, 1, Qt.Key_Up, scrolled), "8/-1", "the recent shown above")
        compare(move(9, -1, Qt.Key_Down, scrolled), "-1/2", "the column shown below")
        compare(move(5, -1, Qt.Key_Down, { recentCount: 6, gridCount: 0, columns: 4 }), "5/-1", "no grid to land on")
    }

    function test_downStopsAtTheLastRow() {
        compare(move(-1, 5, Qt.Key_Down), "-1/9")
        compare(move(-1, 7, Qt.Key_Down), "-1/7", "no cell below")
    }

    function test_leftRightStayInTheirRowsAndMirror() {
        compare(move(0, -1, Qt.Key_Left), "0/-1")
        compare(move(5, -1, Qt.Key_Right), "5/-1", "not into the grid")
        compare(move(3, -1, Qt.Key_Right), "4/-1", "along the row, past what a grid row holds")
        compare(move(-1, 0, Qt.Key_Right), "-1/1")
        compare(move(-1, 9, Qt.Key_Right), "-1/9")
        const rtl = { recentCount: 6, gridCount: 10, columns: 4, mirrored: true }
        compare(move(-1, 1, Qt.Key_Left, rtl), "-1/2", "Left moves forward right-to-left")
        compare(move(-1, 1, Qt.Key_Right, rtl), "-1/0")
    }

    // A view with its own rows (the category sections) moves Up/Down through
    // verticalTarget; -1 on Up leaves the grid (to recents or out).
    function test_moveCursorUsesVerticalTarget() {
        const rows = function(grid, down) { return down ? grid + 2 : (grid >= 2 ? grid - 2 : -1) }
        const g = { recentCount: 0, gridCount: 12, columns: 6, mirrored: false, verticalTarget: rows }
        compare(GridNav.moveCursor({ recent: -1, grid: 0 }, Qt.Key_Down, g), { recent: -1, grid: 2, exit: false })
        compare(GridNav.moveCursor({ recent: -1, grid: 3 }, Qt.Key_Up, g), { recent: -1, grid: 1, exit: false })
        compare(GridNav.moveCursor({ recent: -1, grid: 1 }, Qt.Key_Up, g).exit, true)
        // A -1 on Down (no row below) keeps the cursor where it is.
        const none = function(grid, down) { return -1 }
        compare(GridNav.moveCursor({ recent: -1, grid: 8 }, Qt.Key_Down,
                                   { recentCount: 0, gridCount: 12, columns: 6, mirrored: false, verticalTarget: none }),
                { recent: -1, grid: 8, exit: false })
    }

    // What types into the search field: Shift and keypad do (it was dropped
    // in the f: file list), Ctrl/Alt and control characters do not.
    function test_typedText_data() {
        return [
            { tag: "letter", text: "f", mods: Qt.NoModifier, typed: "f" },
            { tag: "shift", text: "F", mods: Qt.ShiftModifier, typed: "F" },
            { tag: "keypad", text: "7", mods: Qt.KeypadModifier, typed: "7" },
            { tag: "ctrl", text: "f", mods: Qt.ControlModifier, typed: "" },
            { tag: "backspace", text: "\b", mods: Qt.NoModifier, typed: "" },
            { tag: "delete", text: "\u007f", mods: Qt.NoModifier, typed: "" },
            { tag: "none", text: "", mods: Qt.NoModifier, typed: "" },
        ]
    }

    function test_typedText(data) {
        compare(GridNav.typedText(data.text, data.mods), data.typed)
    }

    // Typing on a list or page goes into the search field at its caret, and
    // Backspace deletes there too - before the caret, or what is selected -
    // as in the field itself. It took the last character wherever the caret
    // was (review 2026-12-15, E3-SO).
    TextInput { id: typed }
    function test_backspaceDeletesAtTheCaret() {
        typed.text = "konsole"
        typed.cursorPosition = 3
        const back = { key: Qt.Key_Backspace, text: "\b", modifiers: Qt.NoModifier }
        verify(GridNav.typeIntoField(back, typed))
        compare(typed.text, "kosole")
        compare(typed.cursorPosition, 2)
        typed.select(0, 2)
        verify(GridNav.typeIntoField(back, typed))
        compare(typed.text, "sole", "a selection goes whole")
        typed.cursorPosition = 0
        verify(GridNav.typeIntoField(back, typed))
        compare(typed.text, "sole", "nothing before the caret")
        verify(GridNav.typeIntoField({ key: Qt.Key_K, text: "k", modifiers: Qt.NoModifier }, typed))
        compare(typed.text, "ksole", "typed at the caret")
    }
}
