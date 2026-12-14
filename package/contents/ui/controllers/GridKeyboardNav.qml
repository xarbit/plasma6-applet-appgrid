/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Shared keyboard routing for the app grids (AppGridView, CategoryGridView):
    the arrows over a recents row and the grid (one rule, GridNav.moveCursor),
    Shift+arrow extending the selection, Alt+arrow paging the categories and
    the "type anywhere to search" redirect. Both grids behave the same and
    can't drift apart; each only applies the cursor it is asked to.
*/

import QtQuick

import "../js/gridnav.js" as GridNav

QtObject {
    id: keyNav

    property var searchField: null

    // The grid's cursor (-1 = not there) and shape, bound by the grid.
    property int recentIndex: -1
    property int gridIndex: -1
    property int recentCount: 0
    // The recent at the recents row's leading edge (it may be scrolled).
    property int recentFirst: 0
    property int gridCount: 0
    property int columns: 1
    property bool mirrored: false
    // Optional verticalTarget(grid, down) -> index (-1: Up leaves the grid), for
    // a view whose rows are not one flat grid (GridNav.moveCursor).
    property var verticalTarget: null
    // The grid's GridSelection, and whether multi-selection is on.
    property var selection: null
    property bool selectionActive: false

    signal categoryNavRequested(int direction)
    // Move the grid's cursor here.
    signal cursorRequested(int recentIndex, int gridIndex)
    // An arrow left the grid (Up from its top row): back to the search field.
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
              mirrored: mirrored, verticalTarget: verticalTarget })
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
        const typed = GridNav.typedText(event.text, event.modifiers)
        if (!searchField || typed.length === 0)
            return false
        searchField.forceActiveFocus()
        // At the field's caret, as a person typing there expects (assigning
        // text put it at the end, wherever the caret was).
        searchField.insert(searchField.cursorPosition, typed)
        event.accepted = true
        return true
    }
}
