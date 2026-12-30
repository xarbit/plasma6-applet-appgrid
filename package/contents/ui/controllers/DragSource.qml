/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Shared drag source for any app drag — internal favorites reorder and
    external drag-out (taskbar, panel, desktop, Dolphin). Mirrors Kickoff's
    `dragSource` (see plasma-desktop applets/kickoff/main.qml + BUG 449426):
    keeping the Drag attached on a stable Item — instead of on the recycled
    grid delegate — lets the platform DnD survive GridView re-layout while
    a drag is in flight.

    Usage from a delegate's DragHandler:

        dragSource.beginDrag(rootItem, iconItem, mimeData, handler)

    Helpers:
      isDragInFlight  — convenience for Drag.active, usable anywhere that
                        holds a reference to this source.
      isOwnDrag(drag) — true if the given DropArea drag originated here
                        (vs. an external drag like a .desktop from Dolphin).
*/

pragma ComponentBehavior: Bound

import QtQuick
import org.kde.kirigami as Kirigami

import "../js/constants.js" as Const

Item {
    id: source

    // The delegate Item currently being dragged; AppGridView's reorder
    // DropArea tells its own drag by it (isOwnDrag). The row being moved
    // comes from the grouped model (dragRow()), not from here. The reference
    // can become null mid-drag (delegate recycling when the model swaps
    // tabs), so the identity bits are cached separately below.
    // var, not Item: an AppIconDelegate or a FolderCell, which share no type.
    property var sourceItem: null

    // Cached at beginDrag() so the drop handler can still identify what was
    // being dragged after the source delegate is gone.
    property string sourceStorageId: ""
    // Set when a folder cell is dragged (#18) — empty for app drags.
    property string sourceFolderId: ""

    // Cached selection at beginDrag() — populated only when the dragged item
    // was part of a multi-selection (length > 1). FavoritesReorderArea reads
    // this to skip internal reorder for multi-drags (drag-out only) and the
    // drop target sees the full URL list via Drag.mimeData "text/uri-list".
    property list<string> sourceStorageIds: []
    // The menu path the dragged app was shown under, where its view knows
    // one (the category sections); undefined elsewhere - for a drop on a
    // category tab (CategoryEditing.canDrop).
    property var sourceMenuScope: undefined
    // Every app the drag carries: the multi-selection, or the one app
    // dragged; none for a folder. The one spelling of it.
    readonly property list<string> draggedStorageIds: sourceStorageIds.length > 0 ? sourceStorageIds
        : sourceStorageId.length > 0 ? [sourceStorageId] : []

    // True while the cursor is over the launcher's "drop here to remove" area
    // during a favorites drag-out (#193). The favorites delegate watches this to
    // swap its source cell for a remove (✕) marker, Kickoff-style.
    property bool dropWillRemove: false

    // True while the cursor sits over the Favorites tab with a drag of an app
    // that's already a favourite — the drop is forbidden (re-adding makes no
    // sense). The tab-hover sets it and holds the drag with no action - the
    // forbidden cursor, the drop cancels - and clears it as the drag leaves;
    // the #193 remove area reads it and arms nothing meanwhile.
    property bool blockedOnFavoritesTab: false

    // Fold target armed while a favourite hovers the centre of another favourite
    // (→ create folder) or a folder (→ add to it). The target cell watches these
    // to draw a merge highlight; cleared on drop/exit (issue #18).
    property string foldTargetStorageId: ""
    property string foldTargetFolderId: ""

    readonly property bool isDragInFlight: source.Drag.active

    Drag.dragType: Drag.Automatic
    Drag.supportedActions: Qt.MoveAction | Qt.CopyAction | Qt.LinkAction

    function isOwnDrag(drag) {
        return drag && drag.source === source
    }

    // Drag-target / drag-source predicates the cells query to drive their fold
    // halo and remove-✕ markers. Kept here, on the shared drag state, so the app
    // and folder delegates don't each re-spell the same checks.
    function isFoldTargetApp(storageId) {
        return foldTargetStorageId.length > 0 && foldTargetStorageId === storageId
    }
    function isFoldTargetFolder(folderId) {
        return foldTargetFolderId.length > 0 && foldTargetFolderId === folderId
    }
    function isSourceApp(item, storageId) {
        return sourceItem === item || (storageId.length > 0 && sourceStorageIds.indexOf(storageId) >= 0)
    }
    function isSourceFolder(folderId) {
        return sourceFolderId.length > 0 && sourceFolderId === folderId
    }

    // Off-screen composite for multi-drag stack preview. Up to 3 icons drawn
    // diagonally offset (Dolphin's convention) plus a "+N" badge in the
    // bottom-right when the selection is larger. KDE doesn't expose this
    // helper publicly — every app that wants it (Dolphin, Kickoff, …)
    // reimplements locally, so do the same here.
    Item {
        id: stackComposite
        x: -9999  // off-screen, never visually rendered to the user
        width: 64
        height: 64
        visible: true
        property list<string> icons: []

        Repeater {
            model: Math.min(stackComposite.icons.length, 3)
            delegate: Kirigami.Icon {
                id: stackIcon
                required property int index
                x: index * 8
                y: index * 8
                width: 48
                height: 48
                source: stackComposite.icons[stackIcon.index] || Const.DEFAULT_ICON
            }
        }

        Rectangle {
            visible: stackComposite.icons.length > 3
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            width: Math.max(height, countLabel.contentWidth + Kirigami.Units.largeSpacing)
            height: Kirigami.Units.iconSizes.small
            radius: height / 2
            color: Kirigami.Theme.highlightColor
            border.color: Kirigami.Theme.backgroundColor
            border.width: 1
            Text {
                id: countLabel
                anchors.centerIn: parent
                text: "+" + (stackComposite.icons.length - 3)
                color: Kirigami.Theme.highlightedTextColor
                font.pixelSize: parent.height * 0.65
                font.bold: true
            }
        }
    }

    // What is dragged, read as the drag begins: the grab answers later, when
    // the delegate may be gone or show another app (review 2026-12-21, E1).
    function _identityOf(delegate, sids) {
        return { item: delegate, storageId: delegate.storageId || "", folderId: delegate.folderId || "",
                 storageIds: sids, menuScope: delegate.menuScope }
    }

    // Cache the dragged delegate's identity and go live. Shared by the single
    // and multi grab callbacks.
    function _activate(identity, mimeData, imageUrl) {
        source.sourceItem = identity.item
        source.sourceStorageId = identity.storageId
        source.sourceFolderId = identity.folderId
        source.sourceStorageIds = identity.storageIds
        source.sourceMenuScope = identity.menuScope
        source.Drag.imageSource = imageUrl
        source.Drag.mimeData = mimeData
        source.Drag.active = true
    }

    // Begin a drag on behalf of `delegate` (the delegate Item being dragged),
    // taking the drag pixmap from `iconItem` (single-item) or rendering a
    // stacked preview (multi-item) and advertising `mimeData`. The `handler`
    // parameter is the originating DragHandler — its active flag is re-
    // checked once grabToImage completes so we don't activate a stale drag
    // if the user released before the snapshot was ready.
    function beginDrag(delegate, iconItem, mimeData, handler, sids, iconNames) {
        const multi = sids && sids.length > 1
        const identity = _identityOf(delegate, multi ? sids : [])
        if (multi && iconNames && iconNames.length > 1) {
            stackComposite.icons = iconNames
            // Defer the grab one tick so Kirigami.Icon's source resolution
            // has time to populate. If icons are missing from the theme cache
            // the rendered pixmap may show fallback glyphs — acceptable.
            Qt.callLater(function() {
                stackComposite.grabToImage(function(result) {
                    // Gone with its delegate: no drag.
                    if (!handler || !handler.active) {
                        stackComposite.icons = []
                        return
                    }
                    source._activate(identity, mimeData, result.url)
                    stackComposite.icons = []
                })
            })
            return
        }
        iconItem.grabToImage(function(result) {
            if (!handler || !handler.active) return
            source._activate(identity, mimeData, result.url)
        })
    }

    // Tear down the drag state. Called from a handler's activeChanged when
    // the drag ends (drop or cancel).
    function endDrag() {
        source.Drag.active = false
        source.Drag.imageSource = ""
        source.sourceItem = null
        source.sourceStorageId = ""
        source.sourceFolderId = ""
        source.sourceStorageIds = []
        source.sourceMenuScope = undefined
        source.dropWillRemove = false
        source.blockedOnFavoritesTab = false
        source.foldTargetStorageId = ""
        source.foldTargetFolderId = ""
    }
}
