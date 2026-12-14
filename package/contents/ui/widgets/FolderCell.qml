/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    A grid cell that renders a folder: a rounded tile holding a 2x2 mini-preview
    of its members' icons, plus the folder name below — styled to sit next to the
    app cells (AppIconDelegate). Source-agnostic: it is handed a name and a list
    of member icon names, so it serves both favourites folders and any future
    grouping (issue #18). Emits clicked(); opening is the caller's concern.
*/

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts

import org.kde.kirigami as Kirigami
import org.kde.plasma.components as PlasmaComponents

import "../js/themecolors.js" as ThemeColors
import "../js/richtext.js" as RichText

Item {
    id: root

    property string folderId: ""
    property string folderName: ""
    // Up to four member icon names for the preview, already resolved by the caller.
    property var memberIcons: []
    // How the cell draws (CellStyle).
    required property var cellStyle
    property bool hideLabel: false
    // Shared DragSource + this cell's grid row, so a folder can be drag-reordered
    // through the same path as app cells (issue #18).
    property var dragSource: null

    // 2x2 preview geometry, as fractions of the tile (iconSize).
    readonly property real _previewInset: 0.12
    readonly property real _previewSpacing: 0.08
    readonly property real _removeIconScale: 0.6
    readonly property real _removeDimOpacity: 0.25

    signal clicked()
    signal contextRequested()

    // Read out like an app tile: a button named after the folder.
    Accessible.role: Accessible.Button
    Accessible.name: i18ndc("dev.xarbit.appgrid", "@info accessible name of a favourites folder tile; %1 is the folder name", "Folder %1", root.folderName)
    Accessible.focusable: true
    // A press from an assistive tool opens it like a click (review
    // 2026-12-14, F21-DS).
    Accessible.onPressAction: root.clicked()

    function _beginDrag(handler: DragHandler) {
        if (!dragSource)
            return
        if (!handler.active) {
            dragSource.endDrag()
            return
        }
        // Internal reorder only — a folder has no app mime to advertise.
        dragSource.beginDrag(root, tile, ({}), handler, [], [])
    }

    // Hover / keyboard-current highlight, like an app's.
    CellHighlight {
        kind: CellHighlight.Hover
        // Not while touching: a finger leaves no hover to end.
        shown: root.cellStyle.hoverHighlight && hoverHandler.hovered && !Kirigami.Settings.hasTransientTouchInput
    }
    // A favourite is hovering to drop into this folder (#18).
    CellHighlight {
        kind: CellHighlight.FoldTarget
        shown: !!root.dragSource && root.dragSource.isFoldTargetFolder(root.folderId)
    }

    // The folder tile's rect in this cell's coordinates — the drag-to-folder
    // target zone (#200): landing on it adds to the folder, the rest of the cell
    // reorders.
    readonly property rect iconRect: Qt.rect(contentLayout.x + tileSlot.x,
                                             contentLayout.y + tileSlot.y,
                                             tileSlot.width, tileSlot.height)

    ColumnLayout {
        id: contentLayout
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        anchors.leftMargin: Kirigami.Units.smallSpacing
        anchors.rightMargin: Kirigami.Units.smallSpacing
        spacing: Kirigami.Units.smallSpacing

        // The tile's place in the cell, an app icon's size: the tile grows in
        // it (the Grow hover) without moving the label.
        Item {
            id: tileSlot
            objectName: "tileSlot"
            Layout.alignment: Qt.AlignHCenter
            implicitWidth: root.cellStyle.iconSize
            implicitHeight: root.cellStyle.iconSize

            // The folder tile: a rounded, faintly tinted square the size of an app
            // icon, holding the 2x2 preview inset by a small margin. Grown, it is
            // laid out - and its icons drawn - at the grown size, never stretched.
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
                readonly property bool _showAddMarker: root.dragSource && root.dragSource.isFoldTargetFolder(root.folderId)

                GridLayout {
                    anchors.fill: parent
                    anchors.margins: Math.round(tile.width * root._previewInset)
                    opacity: (parent._showRemoveMarker || parent._showAddMarker) ? root._removeDimOpacity : 1.0
                    visible: !parent._showAddMarker
                    columns: 2
                    rowSpacing: Math.round(tile.width * root._previewSpacing)
                    columnSpacing: Math.round(tile.width * root._previewSpacing)

                    Repeater {
                        model: 4
                        Kirigami.Icon {
                            id: memberIcon
                            required property int index
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            // var, not string: a member's icon may be a QIcon
                            // (a favourited KCM resolved from KAStats), not a name.
                            readonly property var _icon: memberIcon.index < root.memberIcons.length
                                                         ? root.memberIcons[memberIcon.index] : ""
                            source: _icon
                            visible: !!_icon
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

        PlasmaComponents.Label {
            Layout.fillWidth: true
            Layout.preferredHeight: lineCount === 1 ? implicitHeight * 2 : implicitHeight
            visible: !root.hideLabel
            textFormat: Text.PlainText
            text: root.folderName
            font.pointSize: Kirigami.Theme.defaultFont.pointSize * root.cellStyle.fontScale
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignTop
            maximumLineCount: 2
            elide: Text.ElideRight
            wrapMode: Text.Wrap
        }
    }

    HoverHandler {
        id: hoverHandler
        // The hover animation, as on an app tile (not while touching).
        onHoveredChanged: if (hovered && !Kirigami.Settings.hasTransientTouchInput) motion.hoverEntered()
    }

    // With the labels hidden, the name on hover - as an app tile's tooltip
    // does (review 2026-12-13, F30-GLM). The user's own text: shown as typed.
    PlasmaComponents.ToolTip.text: RichText.plainAsRich(root.folderName)
    PlasmaComponents.ToolTip.visible: root.hideLabel && hoverHandler.hovered && root.folderName.length > 0
    PlasmaComponents.ToolTip.delay: Kirigami.Units.toolTipDelay

    // How the tile moves - the app tiles' animations (IconMotion): the hover
    // animation, shake-on-open, a bounce when a finger picks it up.
    IconMotion {
        id: motion
        target: tile
        hoverAnimation: root.cellStyle.hoverAnimation
        hovered: hoverHandler.hovered && !Kirigami.Settings.hasTransientTouchInput
    }
    Connections {
        target: gestures
        function onPickedUpChanged() {
            if (gestures.pickedUp)
                motion.bounce()
        }
    }

    // Shake-on-open: the configured animation, once.
    function shake() {
        motion.play()
    }
    TapHandler {
        acceptedButtons: Qt.LeftButton
        onTapped: root.clicked()
        // A long press with a mouse or a stylus opens the menu, as on an app
        // tile; on a touchscreen it picks the folder up (CellGestures), and
        // the menu - rename, ungroup, launch all - comes on release.
        onLongPressed: if (point.device.type !== PointerDevice.TouchScreen) root.contextRequested()
    }
    TapHandler {
        acceptedButtons: Qt.RightButton
        onTapped: root.contextRequested()
    }

    // Drags: past a threshold with a mouse, after a long press on touch, so
    // a swipe scrolls the grid instead of moving the folder.
    CellGestures {
        id: gestures
        dragEnabled: root.dragSource !== null
        onDragChanged: handler => root._beginDrag(handler)
        onMenuRequested: root.contextRequested()
    }

    readonly property bool dragging: gestures.dragging
    z: dragging ? 10 : 0
}
