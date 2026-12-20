/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    A grid cell that renders a folder: a rounded tile holding a 2x2 mini-preview
    of its members' icons, the folder name below - a GridCell, as the app
    cells (AppIconDelegate) are, so both answer the pointer, the gestures and
    the keyboard alike. Source-agnostic: it is handed a name and a list of
    member icon names, so it serves both favourites folders and any future
    grouping (issue #18). Emits clicked(); opening is the caller's concern.
*/

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts

import org.kde.kirigami as Kirigami

import "../js/constants.js" as Const
import "../js/themecolors.js" as ThemeColors
import "../js/richtext.js" as RichText

GridCell {
    id: root

    property string folderId: ""
    property string folderName: ""
    // Up to four member icon names for the preview, already resolved by the caller.
    property var memberIcons: []

    // 2x2 preview geometry, as fractions of the tile (iconSize).
    readonly property real _previewInset: 0.12
    readonly property real _previewSpacing: 0.08
    readonly property real _removeIconScale: 0.6
    readonly property real _removeDimOpacity: 0.25

    signal clicked()
    signal contextRequested()

    label: root.folderName
    // A favourite is hovering to drop into this folder (#18).
    foldTarget: !!root.dragSource && root.dragSource.isFoldTargetFolder(root.folderId)
    // Read out like an app tile: a button named after the folder.
    accessibleName: i18ndc("dev.xarbit.appgrid", "@info accessible name of a favourites group tile; %1 is the group name", "Group %1", root.folderName)
    // With the labels hidden, the name on hover - as an app tile's tooltip
    // does (review 2026-12-13, F30-GLM), and like it only with tooltips on
    // (review 2026-12-14 second round, F23-DS). The user's own text: shown
    // as typed.
    toolTipShown: root.cellStyle.showTooltips && root.hideLabel && root.hovered && root.folderName.length > 0
    toolTipText: RichText.plainAsRich(root.folderName)

    onActivated: root.clicked()
    // On touch, the menu - rename, ungroup, launch all - comes when a long
    // press that picked the folder up is released.
    onMenuRequested: root.contextRequested()
    onHoverEntered: motion.hoverEntered()
    // Picked up by a long press on touch: a bounce says so.
    onPickedUpChanged: if (root.pickedUp) motion.bounce()
    onDragChanged: handler => {
        if (!root.dragSource)
            return
        if (!handler.active) {
            root.dragSource.endDrag()
            return
        }
        // Internal reorder only — a folder has no app mime to advertise.
        root.dragSource.beginDrag(root, tile, ({}), handler, [], [])
    }

    // Shake-on-open: the configured animation, once - for every grid at
    // once (CellStyle.shakeAll).
    function shake() {
        motion.play()
    }
    Connections {
        target: root.cellStyle
        function onShakeAll() {
            if (root.visible)
                root.shake()
        }
    }

    // How the tile moves - the app tiles' animations (IconMotion): the hover
    // animation, shake-on-open, a bounce when a finger picks it up.
    IconMotion {
        id: motion
        target: tile
        hoverAnimation: root.cellStyle.hoverAnimation
        ownSpeed: root.cellStyle.iconsOwnSpeed
        hovered: root.hovered
    }

    // The tile fills the picture's slot, grown in it (the Grow hover) - laid
    // out, and its icons drawn, at the grown size, never stretched.
    Item {
        id: tileSlot
        objectName: "tileSlot"
        anchors.fill: parent

        // The folder tile: a rounded, faintly tinted square the size of an app
        // icon, holding the 2x2 preview inset by a small margin.
        Rectangle {
            id: tile
            objectName: "tile"
            anchors.centerIn: parent
            width: parent.width * motion.grow
            height: parent.height * motion.grow
            radius: Kirigami.Units.cornerRadius
            color: ThemeColors.tint(Kirigami.Theme.textColor, 0.1)

            // Over the launcher's delete area → yield to a ✕ marker (#18/#193).
            readonly property bool _showRemoveMarker: root.dragSource
                && root.dragSource.dropWillRemove
                && root.dragSource.isSourceFolder(root.folderId)

            // Another favourite is hovering this folder to add to it (#200) →
            // the preview yields to a + marker, mirroring the app-icon fold.
            readonly property bool _showAddMarker: root.foldTarget

            GridLayout {
                anchors.fill: parent
                anchors.margins: Math.round(tile.width * root._previewInset)
                opacity: (tile._showRemoveMarker || tile._showAddMarker) ? root._removeDimOpacity : 1.0
                visible: !tile._showAddMarker
                columns: 2
                rowSpacing: Math.round(tile.width * root._previewSpacing)
                columnSpacing: Math.round(tile.width * root._previewSpacing)

                Repeater {
                    model: 4
                    Kirigami.Icon {
                        id: memberIcon
                        required property int index
                        objectName: "previewIcon" + index
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        // A member, whether or not it names an icon: one
                        // that names none (xdvi's .desktop has no Icon=)
                        // shows the fallback, as its own cell does.
                        readonly property bool _member: memberIcon.index < root.memberIcons.length
                        // var, not string: a member's icon may be a QIcon
                        // (a favourited KCM resolved from KAStats), not a name.
                        readonly property var _icon: _member ? root.memberIcons[memberIcon.index] : ""
                        source: _icon || Const.DEFAULT_ICON
                        visible: _member
                    }
                }
            }

            Kirigami.Icon {
                anchors.centerIn: parent
                width: root.cellStyle.iconSize * root._removeIconScale
                height: width
                visible: tile._showRemoveMarker
                source: "edit-delete-remove"
                color: Kirigami.Theme.negativeTextColor
                Accessible.ignored: true // decorative (F29-DS)
            }

            // Add-to-folder marker: a favourite dwelled on this folder long enough
            // to arm a fold (#200) — replaces the preview, pops to confirm.
            FoldMarker {
                width: root.cellStyle.iconSize * root._removeIconScale
                height: width
                visible: tile._showAddMarker
                source: "list-add"
                Accessible.ignored: true
            }
        }
    }
}
