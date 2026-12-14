/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Grid-scoped keyboard shortcuts for AppGridView. The home for any new
    Shortcut declarations that act on the grid; per-key navigation handlers
    (`Keys.on*Pressed`) stay on the GridView itself because they're bound
    to keyboard focus.

    Currently:
      Ctrl+Shift+Arrow  — reorder the highlighted favorite by one cell

    Usage:
        KeyboardShortcuts { gridView: gridView }
*/

import QtQuick

Item {
    id: shortcuts

    // The owning GridView whose KAStats model the reorder shortcuts mutate.
    // We read its currentIndex, count, effectiveColumns, model,
    // sharedFavoritesModel, and favoritesActive.
    required property GridView gridView

    required property bool sortFavoritesAlphabetically

    // --- Favorites reorder (Ctrl+Shift+Arrow) ---

    // Reactive so the Shortcut `enabled` bindings below re-evaluate when any
    // dependency changes — an imperative function call wouldn't track these
    // inside a binding.
    readonly property bool _canReorder: gridView.favoritesActive
               && gridView.sharedFavoritesModel
               && gridView.model === gridView.sharedFavoritesModel
               && !sortFavoritesAlphabetically
               && gridView.currentIndex >= 0

    // The reorder keys act on the grid only while it holds the focus, as the
    // other shortcuts here do: they are window shortcuts, handled before the
    // focused item, and Ctrl+Shift+Left/Right select a word in the search field
    // (port of main 682d017).
    readonly property bool _keysReorder: _canReorder && gridView.activeFocus

    function reorderTo(target) {
        if (!shortcuts._canReorder) return false
        if (target < 0 || target >= gridView.count
                || target === gridView.currentIndex) return false
        gridView.sharedFavoritesModel.moveRow(gridView.currentIndex, target)
        gridView.currentIndex = target
        return true
    }

    Shortcut {
        objectName: "reorderRight"
        sequence: "Ctrl+Shift+Right"
        enabled: shortcuts._keysReorder && gridView.currentIndex < gridView.count - 1
        onActivated: shortcuts.reorderTo(gridView.currentIndex + 1)
    }
    Shortcut {
        objectName: "reorderLeft"
        sequence: "Ctrl+Shift+Left"
        enabled: shortcuts._keysReorder && gridView.currentIndex > 0
        onActivated: shortcuts.reorderTo(gridView.currentIndex - 1)
    }
    Shortcut {
        objectName: "reorderDown"
        sequence: "Ctrl+Shift+Down"
        enabled: shortcuts._keysReorder
                 && gridView.currentIndex + gridView.effectiveColumns < gridView.count
        onActivated: shortcuts.reorderTo(gridView.currentIndex + gridView.effectiveColumns)
    }
    Shortcut {
        objectName: "reorderUp"
        sequence: "Ctrl+Shift+Up"
        enabled: shortcuts._keysReorder
                 && gridView.currentIndex - gridView.effectiveColumns >= 0
        onActivated: shortcuts.reorderTo(gridView.currentIndex - gridView.effectiveColumns)
    }

    // --- Multi-select (Favorites only) ---

    Shortcut {
        sequence: StandardKey.SelectAll
        enabled: gridView.multiSelectActive && gridView.activeFocus
                 && gridView.count > 0
        onActivated: gridView.selectAllVisible()
    }
    // Delete intentionally gated to the favorites view — the All / category
    // views have nothing to remove (apps are listed, not owned). Silently
    // doing nothing on Delete elsewhere reads as broken UX; better to leave
    // the key unbound there.
    Shortcut {
        sequence: "Delete"
        enabled: gridView.favoritesActive && gridView.multiSelectActive
                 && gridView.activeFocus && gridView.selectionCount > 0
        onActivated: gridView.removeSelectedFromFavorites()
    }
}
