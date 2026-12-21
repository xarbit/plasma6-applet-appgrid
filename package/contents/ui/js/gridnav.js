/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Shared keyboard-navigation helpers for AppGridView and
    CategoryGridView. Pure functions; state stays on the grid.
*/

.pragma library

// Arrow-key move that extends the multi-selection from the anchor
// when one is active, and falls back to a plain move otherwise.
// Caller passes its `selection` object, the live `multiSelectActive`
// flag, the original `event`, the move callback, and a getter that
// returns the current index after the move.
function arrowMoveWithSelection(selection, multiSelectActive, event, moveFn, currentIndexFn) {
    if (multiSelectActive)
        selection.extendOrMove(event, moveFn, currentIndexFn)
    else
        moveFn()
}

// The recents are one row, which may be scrolled: @p recentFirst is the
// index of the recent at its left edge, so what sits above a grid column is
// the recent recentFirst + column.

// Recents landing index when moving UP out of the grid's top row: the recent
// shown above the cell's column, clamped to the last recent.
function recentsLandingFromGrid(column, recentCount, recentFirst) {
    return Math.min(recentFirst + column, recentCount - 1)
}

// Grid landing index when moving DOWN out of the recents row: the column the
// recent is shown above, clamped to the grid's columns and cells.
function gridLandingFromRecents(recentIndex, recentFirst, columns, gridCount) {
    return Math.min(Math.max(0, recentIndex - recentFirst), columns - 1, gridCount - 1)
}

// The cursor of a grid with an optional recents row above it, moved by one
// arrow key. One rule for both grids:
//   - with no cursor yet, any arrow but Up lands on the first cell (the
//     recents row's when it shows); Up returns to the search field;
//   - Up from the recents row, or from the grid's top row without recents,
//     returns to the search field;
//   - Up and Down cross between the recents row and the grid, keeping the
//     column as shown (recentsLandingFromGrid / gridLandingFromRecents);
//   - Left and Right stay within their row set, swapped in a right-to-left
//     layout; a move past an edge stays put.
// @p cursor is { recent, grid } (-1 = not there), @p key one of Qt.Key_Up /
// Down / Left / Right, @p geometry { recentCount, gridCount, columns,
// mirrored, recentFirst (0 when not given), fieldBelow }. With the search
// field below the grid (#221) Down from the last row goes to it, Up from the
// first stays, and with no cursor yet every arrow lands on the first cell. Returns the new { recent, grid, exit }, exit true when the
// key leaves the grid for the search field.
function moveCursor(cursor, key, geometry) {
    const recentCount = geometry.recentCount
    const gridCount = geometry.gridCount
    const columns = Math.max(1, geometry.columns)
    const recentFirst = Math.max(0, geometry.recentFirst || 0)
    let recent = cursor.recent
    let grid = cursor.grid
    const result = (r, g) => ({ recent: r, grid: g, exit: false })
    const exit = { recent: -1, grid: -1, exit: true }
    const fieldBelow = !!geometry.fieldBelow

    if (recent < 0 && grid < 0) {
        if (key === Qt.Key_Up && !fieldBelow)
            return exit
        if (recentCount > 0)
            return result(0, -1)
        return result(-1, gridCount > 0 ? 0 : -1)
    }

    let step = 0
    if (key === Qt.Key_Left)
        step = geometry.mirrored ? 1 : -1
    else if (key === Qt.Key_Right)
        step = geometry.mirrored ? -1 : 1
    if (step !== 0) {
        if (recent >= 0)
            return result(Math.max(0, Math.min(recentCount - 1, recent + step)), -1)
        return result(-1, Math.max(0, Math.min(gridCount - 1, grid + step)))
    }

    // A view whose rows are not one flat grid (the category sections: each section
    // starts a new row) supplies verticalTarget(grid, down) -> index, -1 when
    // Up leaves the grid's first row.
    const vertical = geometry.verticalTarget

    if (key === Qt.Key_Up) {
        if (recent >= 0)
            return fieldBelow ? result(recent, -1) : exit
        if (vertical) {
            const target = vertical(grid, false)
            if (target >= 0)
                return result(-1, target)
        } else if (grid >= columns) {
            return result(-1, grid - columns)
        }
        if (recentCount > 0)
            return result(recentsLandingFromGrid(grid % columns, recentCount, recentFirst), -1)
        return fieldBelow ? result(-1, grid) : exit
    }

    if (key === Qt.Key_Down) {
        if (recent >= 0) {
            if (gridCount > 0)
                return result(-1, gridLandingFromRecents(recent, recentFirst, columns, gridCount))
            return fieldBelow ? exit : result(recent, -1)
        }
        if (vertical) {
            // The last row has none below it (-1, or the same cell): stay
            // put, or leave for a field below, as the flat path does.
            const below = vertical(grid, true)
            if (below >= 0 && below !== grid)
                return result(-1, below)
            return fieldBelow ? exit : result(-1, grid)
        }
        if (grid + columns < gridCount)
            return result(-1, grid + columns)
        // A shorter last row below: its last cell first, as the category
        // sections have it, before the grid is left.
        if (fieldBelow && Math.floor(grid / columns) < Math.floor((gridCount - 1) / columns))
            return result(-1, gridCount - 1)
        return fieldBelow ? exit : result(-1, grid)
    }

    return result(recent, grid)
}

// The text a keystroke types, for "type anywhere to search", or "" when it
// types nothing: control characters (Enter, Esc, Tab, Backspace below 0x20,
// Delete 0x7f) and Ctrl / Alt / Meta combinations are left to their own
// handlers; Shift and keypad keys do type ("F", keypad digits).
function typedText(text, modifiers) {
    const typing = Qt.ShiftModifier | Qt.KeypadModifier
    if ((modifiers & ~typing) || !text || text.length === 0)
        return ""
    const c = text.charCodeAt(0)
    return c < 0x20 || c === 0x7f ? "" : text
}


// Up in a list that hands focus back to the search field: a row up, or at
// the top the field - the way out by keys on every prefix page (the file
// list had none: review 2026-12-15, F13-SO).
function upOrToField(list, field) {
    if (list.currentIndex <= 0 && field)
        field.forceActiveFocus()
    else
        list.decrementCurrentIndex()
}

// Down in such a list: a row down, or at the end the field, where that
// stands below the list (#221).
function downOrToField(list, field, fieldBelow) {
    if (fieldBelow && field && list.currentIndex >= list.count - 1)
        field.forceActiveFocus()
    else
        list.incrementCurrentIndex()
}

// A key in a list that hands typing back to the search field (the prefix
// views): Backspace deletes there, a typed character goes on there; focus
// moves with it. True when the key was used.
function typeIntoField(event, field) {
    if (!field)
        return false
    // Backspace deletes as it does in the field: what is selected, or the
    // character before the caret. It took the last one wherever the caret
    // was (review 2026-12-15, E3-SO).
    if (event.key === Qt.Key_Backspace) {
        field.forceActiveFocus()
        if (field.selectedText.length > 0)
            field.remove(field.selectionStart, field.selectionEnd)
        else if (field.cursorPosition > 0)
            field.remove(field.cursorPosition - 1, field.cursorPosition)
        return true
    }
    const typed = typedText(event.text, event.modifiers)
    if (typed.length === 0)
        return false
    field.forceActiveFocus()
    field.insert(field.cursorPosition, typed)
    return true
}

// Whether Qt key code @p key is a letter key a mnemonic can be (Alt+letter):
// a capital of any cased script, below Qt's special keys (0x01000000 + n),
// which, cut to 16 bits, read as capitals - Super as "S", the menu key as
// "U" (review 2026-12-15, E2-SO). The one rule, for the category bar and
// the search field.
function isLetterKey(key) {
    if (key <= 0x40 || key > 0xFFFF)
        return false
    const ch = String.fromCharCode(key)
    return ch !== ch.toLowerCase()
}
