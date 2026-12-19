/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    One category tab of the category bar (the delegate over its categories):
    selects the category, asks for the category's menu on a right-click, and
    arms open-on-hover.
*/

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts

import org.kde.kirigami as Kirigami
import org.kde.plasma.components as PlasmaComponents

import "../js/richtext.js" as RichText

PlasmaComponents.ToolButton {
    id: root

    // The CategoryBar this tab belongs to.
    required property var bar
    signal contextMenuRequested(string name)
    // Dragged along the bar and let go, its middle at @p x of the row.
    signal moveRequested(string name, real x)

    focusPolicy: Qt.NoFocus
    Layout.fillWidth: true
    Layout.fillHeight: true
    // Icon-only: never squish below the icon + padding; past
    // that the row overflows and scrolls.
    Layout.minimumWidth: root.bar.tabsIconOnly ? root.bar.tabMinWidth : 0
    required property int index
    // The category's key.
    required property string modelData
    readonly property string label: root.bar.tabLabel(root.modelData)
    Kirigami.MnemonicData.enabled: false
    leftPadding: root.bar.tabHPadding
    rightPadding: root.bar.tabHPadding
    text: ""
    contentItem: CategoryTabContent {
        bar: root.bar
        tabId: root.modelData
        label: root.label
        iconSource: root.bar.tabIcon(root.modelData)
    }
    checked: dropArea.takesDrop
             || (!root.bar.hover.wheelScrolling
                 && !root.bar.favoritesActive
                 && root.bar.currentTab === modelData)
    onClicked: {
        root.bar.selectCategory(modelData)
        root.bar.scrollToSelected()
    }
    onHoveredChanged: hovered ? root.bar.hover.enter(modelData)
                              : root.bar.hover.leave(modelData)

    // Icon-only hides the label, so surface the category name
    // on hover; redundant when the label is already shown.
    PlasmaComponents.ToolTip.text: RichText.plainAsRich(root.label)
    PlasmaComponents.ToolTip.visible: hovered && root.bar.tabsIconOnly
    PlasmaComponents.ToolTip.delay: Kirigami.Units.toolTipDelay

    // The category's menu (its menu folder, for the menu editor): a right
    // click, or a finger's long press - a finger has no right button, and
    // the tiles open theirs the same way (review 2026-12-15, F29-SO).
    MouseArea {
        anchors.fill: parent
        acceptedButtons: Qt.RightButton
        onClicked: root.contextMenuRequested(root.modelData)
    }
    TapHandler {
        acceptedDevices: PointerDevice.TouchScreen
        onLongPressed: root.contextMenuRequested(root.modelData)
    }

    // Dragged along the bar with the mouse, while the menu is arranged here
    // (bar.tabsMovable): the tab follows the pointer, the others make room
    // where it would go, and it goes there when let go. A finger flicks the
    // bar instead - its menu has Move Left / Move Right. The strip does not
    // scroll meanwhile (tested).
    //
    // Made room for by a tab dragged past it (the strip says how far).
    property real shift: 0
    signal moveStarted(string name, int index, real width, real x)
    signal moveUpdated(real x)
    // The mouse's presses on the tab, while tabs move: a click selects it,
    // a drag past the threshold moves it - and the strip's Flickable does
    // not take it over to scroll. A finger's touch is let through (flick,
    // long press). The button itself is never pressed meanwhile: a drag
    // handler taking a press over from it left it pressed, lit as selected,
    // and one on an item above it let no click through (the owner's hand
    // tests).
    MouseArea {
        id: mover
        objectName: "tabMover"
        anchors.fill: parent
        enabled: !!root.bar.tabsMovable
        acceptedButtons: Qt.LeftButton
        preventStealing: true
        property real pressX: 0
        property real dx: 0
        property bool moving: false
        readonly property real middle: root.x + root.width / 2
        onPressed: mouse => {
            if (mouse.source !== Qt.MouseEventNotSynthesized) {
                mouse.accepted = false
                return
            }
            pressX = mapToItem(null, mouse.x, mouse.y).x
            dx = 0
        }
        onPositionChanged: mouse => {
            dx = mapToItem(null, mouse.x, mouse.y).x - pressX
            if (!moving && Math.abs(dx) >= Application.styleHints.startDragDistance) {
                moving = true
                root.moveStarted(root.modelData, root.index, root.width, middle)
            }
            if (moving)
                root.moveUpdated(middle + dx)
        }
        onReleased: {
            if (moving) {
                moving = false
                root.moveRequested(root.modelData, middle + dx)
            } else if (containsMouse) {
                root.clicked()
            }
            dx = 0
        }
        // Taken away mid-drag: back where it was, the room closed.
        onCanceled: {
            if (moving) {
                moving = false
                root.moveRequested(root.modelData, middle)
            }
            dx = 0
        }
    }
    down: mover.pressed && !mover.moving ? true : undefined
    transform: [
        Translate {
            x: root.shift
            Behavior on x {
                NumberAnimation { duration: Kirigami.Units.shortDuration; easing.type: Easing.OutCubic }
            }
        },
        Translate { x: mover.moving ? mover.dx : 0 }
    ]
    z: mover.moving ? 1 : 0
    opacity: mover.moving ? 0.8 : 1

    // An app or a category tile dropped here goes into the category
    // (docs/menu-editing.md): the tab shows it will take it, and does not
    // open on the hover - the grid stays where the drag began.
    DropArea {
        id: dropArea
        objectName: "tabDropArea"
        anchors.fill: parent
        enabled: !!root.bar.canDropOnCategory
        property bool takesDrop: false
        function _args(drag) {
            const source = drag.source
            return source ? [source.draggedStorageIds || [], source.sourceFolderId || ""] : [[], ""]
        }
        onEntered: drag => {
            const [sids, folderId] = _args(drag)
            takesDrop = root.bar.canDropOnCategory(root.modelData, sids, folderId)
            drag.accepted = takesDrop
        }
        onExited: takesDrop = false
        onDropped: drop => {
            const [sids, folderId] = _args(drop)
            takesDrop = false
            drop.accepted = root.bar.dropOnCategory(root.modelData, sids, folderId)
        }
    }

    Accessible.name: root.label
    Accessible.role: Accessible.Button
}
