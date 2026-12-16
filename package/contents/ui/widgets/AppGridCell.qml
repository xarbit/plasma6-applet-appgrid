/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    A cell of AppGridView, what the grid knows of every cell: its row, its
    drop zone and the actions the grid asks of it. AppGridView picks the
    kind by the row (a DelegateChooser): AppGridAppCell for an app or a
    favourite, AppGridFolderCell for a favourites or menu folder - each
    builds only its own content (review 2026-12-14, F29-GLM: every folder
    row kept a hidden app cell).
*/

pragma ComponentBehavior: Bound

import QtQuick

Item {
    id: cell

    // The AppGridView this cell belongs to.
    required property var grid
    // The row, as the view's model gives it.
    required property var model
    width: cell.grid.cellWidth
    height: cell.grid.cellHeight

    // A grouped grid (the favourites folders, the menu tree) holds app rows
    // and folder rows; its app rows give the same fields, under the same role
    // names, as the app model's rows.
    readonly property bool _fromGrouped: cell.grid._groupedGrid
    // Under the grid's keyboard cursor (its GridHighlight).
    readonly property bool keyboardCurrent: GridView.isCurrentItem && cell.grid.activeFocus
    // The app's storage id; empty for a folder.
    property string _sid: ""

    // The icon's (or the folder tile's) rect in the cell, set by the kind.
    property rect iconRect
    // Drag-to-folder target zone (#200): the icon, inset a little so it's a
    // tighter target and more of the cell reorders. Landing on it
    // merges/adds; a drag can still pass over a folder.
    readonly property rect foldRect: {
        const m = cell.iconRect.width * cell.grid.foldZoneInset
        return Qt.rect(cell.iconRect.x + m, cell.iconRect.y + m, cell.iconRect.width - 2 * m, cell.iconRect.height - 2 * m)
    }

    // What the grid asks of a cell; each kind does its own.
    // Bounce the icon (Ctrl+D toggle feedback, #193): an app only.
    function bounceFeedback() {}
    // The menu a right-click opens, for the keyboard (review 2026-12-13,
    // F26-DS).
    function openContextMenu() {}
}
