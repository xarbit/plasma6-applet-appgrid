/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    An app icon cell in one of the launcher's grids (the app grid and the By
    Category view): the shared AppIconDelegate set up from its grid — the
    grid's icon and animation settings, drag source, new-app badge and
    multi-selection. The grid binds the app itself (name, icon, storageId,
    …), its index and whether it is the current cell, and handles clicks.
*/

import QtQuick

AppIconDelegate {
    id: cell

    // The grid this cell belongs to. Both grids expose the same names:
    // appsModel, cellStyle, dragSource, and the selection (multiSelectActive,
    // and a GridSelection as `selection`), plus _newAppsRevision for the badge.
    required property var view
    // The index the grid's selection anchor is compared against.
    property int cellIndex: -1
    // False where a badge makes no sense (a favourite row).
    property bool newBadgeAllowed: true

    iconGeneration: view.appsModel ? view.appsModel.iconGeneration : 0
    cellStyle: view.cellStyle
    // Drag-out is allowed from every view (taskbar/panel/Dolphin pinning);
    // internal reorder is gated separately by the grid's drop handling.
    dragSource: view.dragSource

    isNew: {
        void view._newAppsRevision // re-evaluate when the used apps change
        // The switch is the controller's: switched off, it has no new apps
        // (review 2026-12-20, R4).
        return newBadgeAllowed && view.appsModel ? view.appsModel.isNewApp(storageId) : false
    }

    // Selection visuals: `selected` reads the grid's selection map, so toggling
    // any item re-evaluates every cell in one pass; `selectionAnchor` marks the
    // pivot of Shift+click / Shift+Arrow range selection.
    selected: view.multiSelectActive && !!view.selection.selectionSids[storageId]
    selectionAnchor: view.multiSelectActive
                     && view.selection.anchorSid === storageId
                     && view.selection.selectionCount > 0
    // The whole selection rides along when a selected cell is dragged, so the
    // drag-out carries every selected app.
    multiSelectionSids: selected ? view.selection.selectedSids : []
    multiSelectionUrls: selected ? view.selection.selectedUrls : []
    multiSelectionIcons: selected ? view.selection.selectedIcons : []
}
