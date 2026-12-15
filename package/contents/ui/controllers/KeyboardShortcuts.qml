/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Grid-scoped keyboard shortcuts for AppGridView. The home for any new
    Shortcut declarations that act on the grid; per-key navigation handlers
    (`Keys.on*Pressed`) stay on the GridView itself because they're bound
    to keyboard focus.

    Currently:
      Ctrl+Shift+Arrow  — reorder the highlighted favorite by one cell
      Ctrl+A            — select every app shown (multi-select)
      Delete            — remove the selected favourites
      Ctrl+D            — toggle the favourite of the selection or the
                          highlighted app

    Usage:
        KeyboardShortcuts { grid: gridView }
*/

pragma ComponentBehavior: Bound

import QtQuick

Item {
    id: shortcuts

    // The owning AppGridView. The reorder shortcuts move the highlighted entry
    // in its grouped favourites model (the stored order, folders included);
    // we read currentIndex, count, effectiveColumns, model, groupedModel,
    // groupEditable and favoritesActive.
    // The AppGridView the shortcuts drive. var, not the type: views imports
    // controllers, so naming AppGridView here would make the imports circular.
    required property var grid

    required property bool sortFavoritesAlphabetically

    // --- Favorites reorder (Ctrl+Shift+Arrow) ---

    // Reactive so the Shortcut `enabled` bindings below re-evaluate when any
    // dependency changes — an imperative function call wouldn't track these
    // inside a binding.
    readonly property bool _canReorder: shortcuts.grid.favoritesActive
               && shortcuts.grid.groupEditable
               && !!shortcuts.grid.groupedModel
               && shortcuts.grid.model === shortcuts.grid.groupedModel
               && !sortFavoritesAlphabetically
               && shortcuts.grid.currentIndex >= 0

    // The reorder keys act on the grid only while it holds the focus, as the
    // other shortcuts here do: they are window shortcuts, handled before the
    // focused item, and Ctrl+Shift+Left/Right select a word in the search field
    // (review 2026-12-14, E2-DS).
    readonly property bool _keysReorder: _canReorder && shortcuts.grid.activeFocus

    function reorderTo(target) {
        if (!shortcuts._canReorder) return false
        if (target < 0 || target >= shortcuts.grid.count
                || target === shortcuts.grid.currentIndex) return false
        if (!shortcuts.grid.groupedModel.moveEntry(shortcuts.grid.currentIndex, target))
            return false
        shortcuts.grid.currentIndex = target
        return true
    }

    Shortcut {
        objectName: "reorderRight"
        sequence: "Ctrl+Shift+Right"
        enabled: shortcuts._keysReorder && shortcuts.grid.currentIndex < shortcuts.grid.count - 1
        onActivated: shortcuts.reorderTo(shortcuts.grid.currentIndex + 1)
    }
    Shortcut {
        objectName: "reorderLeft"
        sequence: "Ctrl+Shift+Left"
        enabled: shortcuts._keysReorder && shortcuts.grid.currentIndex > 0
        onActivated: shortcuts.reorderTo(shortcuts.grid.currentIndex - 1)
    }
    Shortcut {
        objectName: "reorderDown"
        sequence: "Ctrl+Shift+Down"
        enabled: shortcuts._keysReorder
                 && shortcuts.grid.currentIndex + shortcuts.grid.effectiveColumns < shortcuts.grid.count
        onActivated: shortcuts.reorderTo(shortcuts.grid.currentIndex + shortcuts.grid.effectiveColumns)
    }
    Shortcut {
        objectName: "reorderUp"
        sequence: "Ctrl+Shift+Up"
        enabled: shortcuts._keysReorder
                 && shortcuts.grid.currentIndex - shortcuts.grid.effectiveColumns >= 0
        onActivated: shortcuts.reorderTo(shortcuts.grid.currentIndex - shortcuts.grid.effectiveColumns)
    }

    // --- Multi-select (Favorites only) ---

    Shortcut {
        sequence: StandardKey.SelectAll
        enabled: shortcuts.grid.multiSelectActive && shortcuts.grid.activeFocus
                 && shortcuts.grid.count > 0
        onActivated: shortcuts.grid.selection.selectAllVisible()
    }
    // Delete removes the selected favorites, gated to the favorites view — the
    // All / category views have nothing to remove (apps are listed, not owned),
    // and silently doing nothing there reads as broken, so it stays unbound.
    Shortcut {
        sequence: "Delete"
        enabled: shortcuts.grid.favoritesActive && shortcuts.grid.multiSelectActive
                 && shortcuts.grid.activeFocus && shortcuts.grid.selection.selectionCount > 0
        onActivated: shortcuts.grid.removeSelectedFromFavorites()
    }
    // Ctrl+D toggles the favourite state of the highlighted app, or the whole
    // selection — browser-style bookmark, in any view (#193). Gated on grid
    // focus so it never fires while typing in the search field; needs either a
    // selection or a highlighted row (the selection's virtualIndex covers recents + grid).
    Shortcut {
        sequence: "Ctrl+D"
        enabled: shortcuts.grid.activeFocus
                 && (shortcuts.grid.selection.selectionCount > 0 || shortcuts.grid.selection.virtualIndex >= 0)
        onActivated: shortcuts.grid.toggleFavoritesForSelectionOrCurrent()
    }
}
