/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    What every grid cell is, whatever it shows - an app (AppIconDelegate) or
    a folder (FolderCell): the pointer (a MouseArea, as CellGestures expects:
    clicks, hover and the keyboard stay with it), the gestures (CellGestures:
    a drag past a threshold with a mouse, after a long press on touch), the
    highlights, the tooltip, the accessible button, and the layout - the
    picture in an icon-sized slot over the name (CellLabel). A kind puts its
    picture in the slot (its children) and answers activated() and
    menuRequested().

    One shell, so the two tiles cannot drift apart again (review 2026-12-14,
    R1-DS (F2)): they had - the accessible name on a child, a tap on a folder
    taken as a right click.
*/

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.plasma.components as PlasmaComponents

import "../controllers"

Item {
    id: cell

    // How the cell draws (CellStyle).
    required property CellStyle cellStyle
    // The name under the picture.
    property string label: ""
    property bool hideLabel: false
    // Shared DragSource (Kickoff's pattern, BUG 449426); null disables drags.
    property DragSource dragSource: null
    // Whether this cell can be dragged at all.
    property bool dragEnabled: dragSource !== null

    // Part of the multi-selection, and its anchor (Shift+click pivots there).
    property bool selected: false
    // The keyboard cursor is on it (the view draws the cursor): it says it
    // has the focus, so a screen reader follows the cursor through the grid
    // - the grid had the focus, never a cell (review 2026-12-15, F28-SO).
    property bool keyboardCurrent: false
    property bool selectionAnchor: false
    // Another favourite rests over this cell to fold into it (#18, #200).
    property bool foldTarget: false

    // The hover tooltip: when it shows, and its text (rich text the kind
    // has escaped: the attached tooltip is AutoText).
    property bool toolTipShown: false
    property string toolTipText: ""

    property string accessibleName: label
    property string accessibleDescription: ""

    // The picture: the kind's children, in the icon-sized slot.
    default property alias art: artSlot.data

    // The picture's rect in this cell - the drop zone for drag-to-folder:
    // landing on it folds, the rest of the cell reorders (#200).
    readonly property rect iconRect: Qt.rect(contentLayout.x + artSlot.x, contentLayout.y + artSlot.y, artSlot.width, artSlot.height)

    // A pointer over the cell. Not while the user is touching: a finger
    // leaves no hover to end, so highlight, tooltip and the hover animation
    // would stay on the last cell touched.
    readonly property bool hovered: pointer.containsMouse && !Kirigami.Settings.hasTransientTouchInput
    readonly property bool dragging: gestures.dragging
    // Picked up by a long press on touch, until the finger lifts.
    readonly property bool pickedUp: gestures.pickedUp

    // A left click (or an assistive tool's press): @p mouse carries button,
    // modifiers and position.
    signal activated(var mouse)
    // The menu: a right click, a long press with a mouse, a touch long press
    // released without moving.
    signal menuRequested(real x, real y)
    // The pointer arrived (the hover animation).
    signal hoverEntered()
    // Play the configured animation once (the shake on open), or bounce (the
    // app's favourite was toggled by Ctrl+D, #193): the kind has the picture.
    signal shakeRequested()
    signal bounceRequested()
    // The app the cell shows; none for a folder.
    property string appId: ""
    // For every grid at once.
    Connections {
        target: cell.cellStyle
        function onShakeAll() {
            if (cell.visible)
                cell.shakeRequested()
        }
        function onBounce(sids) {
            if (cell.visible && cell.appId !== "" && sids.includes(cell.appId))
                cell.bounceRequested()
        }
    }
    // A drag handler went active or inactive: start or end the drag.
    signal dragChanged(DragHandler handler)

    // Lifted above its neighbours while dragged.
    z: dragging ? 10 : 0

    Accessible.role: Accessible.Button
    Accessible.name: cell.accessibleName
    Accessible.description: cell.accessibleDescription
    Accessible.focusable: true
    Accessible.focused: cell.keyboardCurrent
    // A press from an assistive tool opens it like a click (F21-DS).
    Accessible.onPressAction: cell.activated({ button: Qt.LeftButton, modifiers: Qt.NoModifier, x: 0, y: 0 })

    PlasmaComponents.ToolTip.text: cell.toolTipShown ? cell.toolTipText : ""
    PlasmaComponents.ToolTip.visible: cell.toolTipShown && cell.toolTipText.length > 0
    PlasmaComponents.ToolTip.delay: Kirigami.Units.toolTipDelay

    // The cues below are only ever shown on a few cells at a time: the drag
    // one is loaded on demand rather than built in every cell.
    Loader {
        anchors.fill: parent
        anchors.margins: Kirigami.Units.smallSpacing
        active: cell.dragging
        sourceComponent: Rectangle {
            radius: Kirigami.Units.cornerRadius
            color: Kirigami.Theme.highlightColor
            opacity: 0.25
        }
    }
    // The hover highlight, gated by hoverHighlight (the keyboard's current
    // cell is the grid's GridHighlight). A selected cell shows the selection
    // halo instead. Below the content, so the picture and name stay legible.
    CellHighlight {
        kind: CellHighlight.Hover
        shown: cell.cellStyle.hoverHighlight && cell.hovered && !cell.selected && !cell.dragging
    }
    CellHighlight {
        kind: cell.selectionAnchor ? CellHighlight.Anchor : CellHighlight.Selected
        shown: cell.selected && !cell.dragging
    }
    CellHighlight {
        kind: CellHighlight.FoldTarget
        shown: cell.foldTarget
    }

    // Picture + name, centred vertically: the cell's height budget is a
    // little taller than two lines, and centring splits the slack top and
    // bottom rather than pooling it under the name (Kickoff).
    ColumnLayout {
        id: contentLayout
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        anchors.leftMargin: Kirigami.Units.smallSpacing
        anchors.rightMargin: Kirigami.Units.smallSpacing
        spacing: Kirigami.Units.smallSpacing

        // The picture's place, an icon's size: a picture grows in it (the
        // Grow hover) without moving the name.
        Item {
            id: artSlot
            objectName: "artSlot"
            Layout.alignment: Qt.AlignHCenter
            implicitWidth: cell.cellStyle.iconSize
            implicitHeight: cell.cellStyle.iconSize
        }

        CellLabel {
            cellStyle: cell.cellStyle
            visible: !cell.hideLabel
            text: cell.label
        }
    }

    MouseArea {
        id: pointer
        // The highlight's inset, not the whole cell: hover and clicks react
        // over the visible highlight, and the gap between tiles stays neutral
        // - a clearer target for drop-between reordering (#200).
        anchors.fill: parent
        anchors.margins: Kirigami.Units.smallSpacing
        hoverEnabled: true
        acceptedButtons: Qt.LeftButton | Qt.RightButton
        cursorShape: cell.dragging ? Qt.ClosedHandCursor : Qt.ArrowCursor

        onEntered: if (!Kirigami.Settings.hasTransientTouchInput) cell.hoverEntered()
        onClicked: mouse => {
            if (mouse.button === Qt.RightButton)
                cell.menuRequested(mouse.x, mouse.y)
            else
                cell.activated(mouse)
        }
        // A long press with a mouse, touchpad or stylus opens the menu; on a
        // touchscreen the long press picks the cell up (CellGestures), and
        // the menu comes on release. Told apart by whether a finger is on the
        // cell, not by the event's source: Qt hands pressAndHold a
        // synthesized source for every device.
        onPressAndHold: mouse => {
            if (!gestures.touching)
                cell.menuRequested(mouse.x, mouse.y)
        }
    }

    CellGestures {
        id: gestures
        dragEnabled: cell.dragEnabled
        onDragChanged: handler => cell.dragChanged(handler)
        onMenuRequested: position => cell.menuRequested(position.x, position.y)
    }
}
