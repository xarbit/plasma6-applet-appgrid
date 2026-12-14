/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    A folder cell of AppGridView: a favourites folder or a menu folder.
    Opening it and its menu go to the grid.
*/

pragma ComponentBehavior: Bound

import QtQuick

AppGridCell {
    id: cell

    iconRect: tile.iconRect

    function openContextMenu() { cell.grid.folderContextMenuRequested(cell.model.folderId) }

    FolderCell {
        id: tile
        anchors.fill: parent
        folderId: cell.model.folderId || ""
        folderName: cell.model.display || ""
        memberIcons: cell.model.memberIcons || []
        cellStyle: cell.grid.cellStyle
        hideLabel: cell.grid.hideLabelsOnFavorites && cell.grid.favoritesActive
        dragSource: cell.grid.dragSource
        // Record the tile as current so focus returns here when the folder
        // closes (e.g. Esc), not to the search field.
        onClicked: {
            cell.grid._byPointer()
            cell.grid.currentIndex = cell.model.index
            cell.grid.openFolderRequested(cell.model.folderId)
        }
        onContextRequested: cell.openContextMenu()
    }

    Connections {
        target: cell.grid
        function onShakeAllIcons() { tile.shake() }
    }
}
