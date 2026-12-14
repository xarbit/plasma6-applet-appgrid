/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    An app cell of AppGridView: an app, or a favourite (a KActivities row,
    keyed by its favourite id). Clicks go to the grid.
*/

pragma ComponentBehavior: Bound

import QtQuick

AppGridCell {
    id: cell

    _sid: cell.model.storageId || ""
    iconRect: icon.iconRect

    function bounceFeedback() { icon.bounceFeedback() }
    function openContextMenu() {
        cell.grid.host.appMenuRequested(cell._sid, cell.model.desktopFile || "", cell.grid.selection.sidList())
    }

    AppCell {
        id: icon
        anchors.fill: parent
        view: cell.grid
        cellIndex: cell.model.index
        appName: cell.model.name || ""
        appIcon: cell.model.iconName || cell.grid.defaultIcon
        // The shuffle swaps the app grid's icons only.
        displayIcon: cell._fromGrouped ? "" : cell.grid.shuffle.iconAt(cell.model.index)
        appGenericName: cell.model.genericName || ""
        appComment: cell.model.comment || ""
        installSource: cell.model.installSource || ""
        hideLabel: cell.grid.hideLabelsOnFavorites && cell.grid.favoritesActive
        newBadgeAllowed: !cell._fromGrouped
        storageId: cell._sid
        desktopFile: cell.model.desktopFile || ""

        onClicked: function(mouse) {
            if (mouse.button === Qt.RightButton) {
                // Selection persists across right-click so the menu can
                // surface "Add to selection" / "Remove from selection".
                cell.openContextMenu()
                return
            }
            if (cell.grid.multiSelectActive) {
                cell.grid.currentIndex = cell.model.index
                if (cell.grid.selection.applyClickModifiers(mouse, cell.model.index)) return
            }
            cell.grid.selection.clear()
            // A grouped grid launches by id, not by row.
            if (cell._fromGrouped)
                cell.grid.launchFavorite(cell._sid)
            else
                cell.grid.host.launchAppRequested(cell.model.index)
        }
        onShuffleRequested: {
            if (!cell._fromGrouped)
                cell.grid.shuffle.shuffle(cell.model.index)
        }
    }

    Connections {
        target: cell.grid
        function onShakeAllIcons() { icon.shake() }
    }
}
