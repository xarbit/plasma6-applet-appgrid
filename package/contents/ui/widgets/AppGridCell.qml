/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    A cell of AppGridView: an app, a favourite (a KActivities row, keyed by
    its favourite id) or a favourites/menu folder. Resolves what the row is
    and shows a FolderCell or an AppCell for it; clicks go to the grid.
*/

pragma ComponentBehavior: Bound

import QtQuick
import dev.xarbit.appgrid.models


Item {
    id: delegateRoot

    // The AppGridView this cell belongs to.
    required property var grid
    // The row, as the view's model gives it.
    required property var model
    width: delegateRoot.grid.cellWidth
    height: delegateRoot.grid.cellHeight

    // A grouped grid (the favourites folders, the menu tree) holds app rows
    // and folder rows; its app rows give the same fields, under the same role
    // names, as the app model's rows. Their launch goes by id, not by row.
    readonly property bool _fromGrouped: delegateRoot.grid._groupedGrid
    readonly property bool _isFolder: _fromGrouped && delegateRoot.model.entryType === AbstractGroupedModel.Folder
    readonly property string _sid: _isFolder ? "" : (delegateRoot.model.storageId || "")
    // Drag-to-folder target zone (#200): the folder's tile or the app's icon,
    // inset a little so it's a tighter target and more of the cell reorders.
    // Landing on it merges/adds; a drag can still pass over a folder.
    readonly property rect foldRect: {
        const r = (_isFolder && folderLoader.item) ? (folderLoader.item as FolderCell).iconRect : iconDelegate.iconRect
        const m = r.width * delegateRoot.grid.foldZoneInset
        return Qt.rect(r.x + m, r.y + m, r.width - 2 * m, r.height - 2 * m)
    }

    // Bounce this cell's app icon (Ctrl+D toggle feedback, #193). Folder rows
    // have no favourite to toggle, so they never get here.
    function bounceFeedback() { iconDelegate.bounceFeedback() }

    // A folder tile only for folder rows: most cells are apps (and the flat
    // All-apps grid has no folders), so don't build a hidden FolderCell in
    // every one of them.
    Loader {
        id: folderLoader
        anchors.fill: parent
        active: delegateRoot._isFolder
        sourceComponent: FolderCell {
            folderId: delegateRoot._isFolder ? (delegateRoot.model.folderId || "") : ""
            folderName: delegateRoot._isFolder ? (delegateRoot.model.display || "") : ""
            memberIcons: delegateRoot.model.memberIcons || []
            cellStyle: delegateRoot.grid.cellStyle
            hideLabel: delegateRoot.grid.hideLabelsOnFavorites && delegateRoot.grid.favoritesActive
            dragSource: delegateRoot.grid.dragSource
            // Record the tile as current so focus returns here when the folder
            // closes (e.g. Esc), not to the search field.
            onClicked: {
                delegateRoot.grid.currentIndex = delegateRoot.model.index
                delegateRoot.grid.openFolderRequested(delegateRoot.model.folderId)
            }
            onContextRequested: delegateRoot.grid.folderContextMenuRequested(delegateRoot.model.folderId)
        }
    }


    // The menu a right-click opens, for the keyboard (review 2026-12-13,
    // F26-DS): the folder's, or the app's with the selection.
    function openContextMenu() {
        if (delegateRoot._isFolder)
            delegateRoot.grid.folderContextMenuRequested(delegateRoot.model.folderId)
        else
            delegateRoot.grid.host.appMenuRequested(delegateRoot._sid, delegateRoot.model.desktopFile || "", delegateRoot.grid.selection.sidList())
    }

    AppCell {
        id: iconDelegate
        anchors.fill: parent
        view: delegateRoot.grid
        cellIndex: delegateRoot.model.index
        visible: !delegateRoot._isFolder
        appName: delegateRoot.model.name || ""
        appIcon: delegateRoot.model.iconName || delegateRoot.grid.defaultIcon
        // The shuffle swaps the app grid's icons only.
        displayIcon: delegateRoot._fromGrouped ? "" : delegateRoot.grid.shuffle.iconAt(delegateRoot.model.index)
        appGenericName: delegateRoot.model.genericName || ""
        appComment: delegateRoot.model.comment || ""
        installSource: delegateRoot.model.installSource || ""
        hideLabel: delegateRoot.grid.hideLabelsOnFavorites && delegateRoot.grid.favoritesActive
        newBadgeAllowed: !delegateRoot._fromGrouped
        storageId: delegateRoot._sid
        desktopFile: delegateRoot.model.desktopFile || ""

        onClicked: function(mouse) {
            if (mouse.button === Qt.RightButton) {
                // Selection persists across right-click so the menu can
                // surface "Add to selection" / "Remove from selection".
                delegateRoot.grid.host.appMenuRequested(delegateRoot._sid, delegateRoot.model.desktopFile || "", delegateRoot.grid.selection.sidList())
                return
            }
            if (delegateRoot.grid.multiSelectActive) {
                delegateRoot.grid.currentIndex = delegateRoot.model.index
                if (delegateRoot.grid.selection.applyClickModifiers(mouse, delegateRoot.model.index)) return
            }
            delegateRoot.grid.selection.clear()
            if (delegateRoot._fromGrouped) {
                delegateRoot.grid.launchFavorite(delegateRoot._sid)
            } else {
                delegateRoot.grid.host.launchAppRequested(delegateRoot.model.index)
            }
        }
        onShuffleRequested: {
            if (!delegateRoot._fromGrouped)
                delegateRoot.grid.shuffle.shuffle(delegateRoot.model.index)
        }
    }

    Connections {
        target: delegateRoot.grid
        function onShakeAllIcons() {
            if (delegateRoot._isFolder && folderLoader.item)
                (folderLoader.item as FolderCell).shake()
            else
                iconDelegate.shake()
        }
    }
}
