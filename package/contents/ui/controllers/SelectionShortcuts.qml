/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    The keys that act on a grid's selection, the same in the app grid and in
    the category sections - written twice before, and the sections' Ctrl+D
    gave no sign (review 2026-12-21, F23):
      Ctrl+A  - select every app shown (multi-select)
      Ctrl+D  - the favourite of the selection, or of the highlighted app, on
                or off, as a browser's bookmark; the apps bounce (#193)
    Only while the grid has the focus: never as one types in the field.
*/

import QtQuick

Item {
    id: shortcuts

    // The grid: activeFocus, multiSelectActive, host. var, not a type: views
    // imports controllers.
    required property var grid
    required property GridSelection selection
    // The apps in the grid.
    required property int count

    readonly property var _favorites: grid.host.favoritesManager
    readonly property bool _hasTarget: selection.selectionCount > 0 || selection.virtualIndex >= 0

    // Add all if any is missing, else remove all, so a mixed selection has
    // one predictable result. sidAt is "" for a folder, which is skipped.
    function toggleFavorites() {
        if (!_favorites)
            return
        const sids = selection.selectionCount > 0 ? selection.sidList()
                                                  // sidAt is SelectionState's function property; qmllint does not see it.
                                                  : [selection.sidAt(selection.virtualIndex)] // qmllint disable missing-property
        grid.cellStyle.bounce(_favorites.toggleAll(sids))
        selection.clear()
    }

    Shortcut {
        objectName: "selectAll"
        sequence: StandardKey.SelectAll
        enabled: shortcuts.grid.activeFocus && shortcuts.grid.multiSelectActive && shortcuts.count > 0
        onActivated: shortcuts.selection.selectAllVisible()
    }
    Shortcut {
        objectName: "toggleFavorite"
        sequence: "Ctrl+D"
        enabled: shortcuts.grid.activeFocus && !!shortcuts._favorites && shortcuts._hasTarget
        onActivated: shortcuts.toggleFavorites()
    }
}
