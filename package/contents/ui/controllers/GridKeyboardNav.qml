/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Shared keyboard routing for the app grids (AppGridView, CategoryGridView):
    the arrows over a recents row and the grid (one rule, GridNav.moveCursor),
    Shift+arrow extending the selection, Alt+arrow paging the categories,
    Home/End/PageUp/PageDown, the menu key, Space selecting and the "type
    anywhere to search" redirect. Both grids behave the same and
    can't drift apart; each only applies the cursor it is asked to.
*/

import QtQuick

import "../js/gridnav.js" as GridNav

QtObject {
    id: keyNav

    property var searchField: null
    // It stands below the grid: Down leaves for it, not Up.
    property bool fieldBelow: false

    // The grid's cursor (-1 = not there) and shape, bound by the grid.
    property int recentIndex: -1
    property int gridIndex: -1
    property int recentCount: 0
    // The recent at the recents row's leading edge (it may be scrolled).
    property int recentFirst: 0
    property int gridCount: 0
    property int columns: 1
    property bool mirrored: false
    // The rows one page holds, for PageUp/PageDown.
    property int pageRows: 1
    // Optional verticalTarget(grid, down) -> index (-1: Up leaves the grid), for
    // a view whose rows are not one flat grid (GridNav.moveCursor).
    property var verticalTarget: null
    // The grid's GridSelection, and whether multi-selection is on.
    property var selection: null
    property bool selectionActive: false

    signal categoryNavRequested(int direction)
    // Move the grid's cursor here.
    signal cursorRequested(int recentIndex, int gridIndex)
    // An arrow left the grid (Up from its top row, or Down from its last with
    // the field below): back to the search field.
    signal exitRequested()

    // An arrow key on the grid. Alt+Left/Right pages the categories; Shift
    // extends the selection through the cell moved to.
    function handleArrow(event) {
        const direction = event.key === Qt.Key_Left ? -1 : event.key === Qt.Key_Right ? 1 : 0
        if (direction !== 0 && handleAltArrow(event, direction))
            return
        event.accepted = true
        const next = GridNav.moveCursor({ recent: recentIndex, grid: gridIndex }, event.key,
            { recentCount: recentCount, recentFirst: recentFirst, gridCount: gridCount, columns: columns,
              mirrored: mirrored, verticalTarget: verticalTarget, fieldBelow: fieldBelow })
        if (next.exit) {
            exitRequested()
            return
        }
        const move = () => cursorRequested(next.recent, next.grid)
        // The first landing is a plain move: there is nothing to extend from.
        if (recentIndex < 0 && gridIndex < 0 || !selection)
            move()
        else
            GridNav.arrowMoveWithSelection(selection, selectionActive, event, move,
                                           () => selection.virtualIndex)
    }

    // A grid's other keys, in order: Home/End/PageUp/PageDown, the menu key
    // (openMenu() opens the current item's menu, true when it did), Space
    // toggling the current item's selection, and typing into the search
    // field. One handler for both grids (review 2026-12-15, F14-SO). Returns
    // true when the keystroke went to the search field: the grid then drops
    // its cursor.
    function handleKey(event, openMenu) {
        if (handleJump(event))
            return false
        if (isMenuKey(event) && openMenu()) {
            event.accepted = true
            return false
        }
        // Caught here, not in Keys.onSpacePressed: a recent's or cell's
        // Space typed a space into the search (review 2026-12-14, F14-GLM).
        if (event.key === Qt.Key_Space && selectionActive && selection && (recentIndex >= 0 || gridIndex >= 0)) {
            if (recentIndex >= 0)
                selection.toggleRecentAt(recentIndex)
            else
                selection.toggleSelectionAt(gridIndex)
            event.accepted = true
            return false
        }
        return forwardTyping(event)
    }

    // The menu key or Shift+F10 asks for the current item's context menu, as
    // a right click does: the platform's keys for it. One rule for every
    // grid - the sections had none (review 2026-12-15, F12-SO).
    function isMenuKey(event) {
        return event.key === Qt.Key_Menu || (event.key === Qt.Key_F10 && event.modifiers === Qt.ShiftModifier)
    }

    // Home/End: the first and last app; PageUp/PageDown: a page of rows,
    // row by row through the same rule as the arrows, so the category
    // sections count right (review 2026-12-14, F12-GLM). Returns true when
    // it took the key.
    function handleJump(event) {
        const k = event.key
        if (k !== Qt.Key_Home && k !== Qt.Key_End && k !== Qt.Key_PageUp && k !== Qt.Key_PageDown)
            return false
        event.accepted = true
        if (gridCount <= 0)
            return true
        if (k === Qt.Key_Home || k === Qt.Key_End) {
            cursorRequested(-1, k === Qt.Key_Home ? 0 : gridCount - 1)
            return true
        }
        const arrow = k === Qt.Key_PageDown ? Qt.Key_Down : Qt.Key_Up
        let grid = gridIndex >= 0 ? gridIndex : 0
        for (let i = 0; i < Math.max(1, pageRows); ++i) {
            const next = GridNav.moveCursor({ recent: -1, grid: grid }, arrow,
                { recentCount: 0, recentFirst: 0, gridCount: gridCount, columns: columns,
                  mirrored: mirrored, verticalTarget: verticalTarget })
            if (next.exit || next.grid < 0 || next.grid === grid)
                break
            grid = next.grid
        }
        cursorRequested(-1, grid)
        return true
    }

    // Alt+Left/Right pages the category bar instead of moving the cursor. Returns
    // true when it handled the event (the caller then skips its own move).
    function handleAltArrow(event, direction) {
        if (!(event.modifiers & Qt.AltModifier))
            return false
        // The previous / next category in reading order: mirrored in a
        // right-to-left layout, as the plain arrows are (F24-GLM).
        keyNav.categoryNavRequested(mirrored ? -direction : direction)
        event.accepted = true
        return true
    }

    // Redirect a printable keystroke to the search field (type anywhere to
    // search). Control chars (Enter / Esc / Tab / Backspace below 0x20, Delete
    // 0x7f) and Ctrl / Alt / Meta keys are left for the specific handlers;
    // Shift and keypad keys still type ("F", keypad digits). Returns true when
    // it forwarded.
    function forwardTyping(event) {
        // Backspace does nothing from a grid, as before: only the prefix
        // lists hand it to the field (typeIntoField deletes there).
        if (event.key === Qt.Key_Backspace || !GridNav.typeIntoField(event, searchField))
            return false
        event.accepted = true
        return true
    }
}
