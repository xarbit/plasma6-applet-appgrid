/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    One category tab of the category bar (the delegate over its categories):
    selects the category, asks for the category's menu on a right-click (a
    finger's long press), and arms open-on-hover. While the menu is arranged
    in AppGrid it also moves along the bar (CategoryTabMover; the strip
    makes room and places it) and takes an app or a category tile dropped
    on it (the bar's categoryDropAction / dropOnCategory).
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
    // The tab dragged: picked up, at @p x (the row's) as it goes.
    signal moveStarted(string name, int index, real width, real x)
    signal moveUpdated(real x)
    // Taken away mid-drag: it stays where it was.
    signal moveCanceled()
    // Made room for by a tab dragged past it (the strip says how far).
    property real shift: 0
    // Dragged: how far the strip scrolled on under it meanwhile.
    property real scrolledBy: 0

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
    // The selected tab only: a drop target has its own mark (U5).
    checked: !root.bar.hover.wheelScrolling
             && !root.bar.favoritesActive
             && root.bar.currentTab === modelData
    // A drag over it that it takes, and whether it adds (the "+") rather
    // than moves.
    readonly property bool dropTarget: dropArea.takesDrop
    readonly property bool dropAdds: dropTarget && dropArea.offered === Qt.CopyAction
    onClicked: activate()
    // Selected: by a click, a tap or the keyboard.
    function activate() {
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
    // While tabs move, the mover opens it - on the release of a long press.
    // Its press takes the touch from this handler too (tested), but off it
    // is said outright: a menu at the hold would take the drag.
    TapHandler {
        enabled: !mover.enabled
        acceptedDevices: PointerDevice.TouchScreen
        onLongPressed: root.contextMenuRequested(root.modelData)
    }

    // Moved along the bar while the menu is arranged here (bar.tabsMovable):
    // the mouse drags it, a finger after a long press (CategoryTabMover).
    // The others make room where it would go; it lands there.
    CategoryTabMover {
        id: mover
        objectName: "tabMover"
        tab: root
        enabled: !!root.bar.tabsMovable
    }
    down: mover.enabled ? mover.pressed && !mover.moving && !mover.lifted : pressed
    transform: [
        Translate {
            x: root.shift
            Behavior on x {
                NumberAnimation { duration: Kirigami.Units.shortDuration; easing.type: Easing.OutCubic }
            }
        },
        Translate { x: mover.moving ? mover.dx + root.scrolledBy : 0 }
    ]
    z: mover.moving || mover.lifted ? 1 : 0
    opacity: mover.moving ? 0.8 : 1
    // Lifted by a long press: shown picked up.
    scale: mover.lifted ? 1.1 : 1
    Behavior on scale {
        NumberAnimation { duration: Kirigami.Units.shortDuration }
    }

    // An app or a category tile dropped here goes into the category
    // (docs/menu-editing.md): the tab shows it will take it - the pointer
    // KDE's copy mark where it is added, not moved (Ctrl, or an app in
    // several categories there) - and does not open on the hover; the grid
    // stays where the drag began.
    DropArea {
        id: dropArea
        objectName: "tabDropArea"
        anchors.fill: parent
        enabled: !!root.bar.categoryDropAction
        property bool takesDrop: false
        // What it offers the drag now - the pointer shows it (copy: the "+").
        property int offered: Qt.IgnoreAction
        // What the drag carries: its apps, a category tile, and the menu
        // path it was shown under where its view knows one (a section's);
        // Ctrl: Plasma's copy action, the one way a modifier reaches a drag
        // target under Wayland.
        function _args(drag) {
            const source = drag.source
            const copy = drag.proposedAction === Qt.CopyAction
            return source ? [source.draggedStorageIds || [], source.sourceFolderId || "", source.sourceMenuScope, copy]
                          : [[], "", undefined, copy]
        }
        function _offer(drag) {
            const [sids, folderId, scope, copy] = _args(drag)
            const action = root.bar.categoryDropAction(root.modelData, sids, folderId, scope, copy)
            takesDrop = action !== ""
            offered = !takesDrop ? Qt.IgnoreAction : action === "add" ? Qt.CopyAction : Qt.MoveAction
            if (takesDrop)
                drag.accept(offered)
            else
                drag.accepted = false
        }
        onEntered: drag => _offer(drag)
        // A modifier pressed or let go over it: offered anew.
        onPositionChanged: drag => _offer(drag)
        onExited: takesDrop = false
        onDropped: drop => {
            const [sids, folderId, scope, copy] = _args(drop)
            takesDrop = false
            const action = root.bar.categoryDropAction(root.modelData, sids, folderId, scope, copy)
            if (action !== "" && root.bar.dropOnCategory(root.modelData, sids, folderId, scope, copy))
                drop.accept(action === "add" ? Qt.CopyAction : Qt.MoveAction)
            else
                drop.accepted = false
        }
    }

    // Where a drop goes: an outline, not the selected look - a drag over
    // the bar showed two lit tabs, "where I am" and "where it goes" alike
    // (review 2026-12-20, U5); the "+" where it is added, as the pointer's
    // copy mark says.
    Rectangle {
        objectName: "tabDropMark"
        anchors.fill: parent
        visible: root.dropTarget
        color: "transparent"
        radius: Kirigami.Units.smallSpacing
        border.width: 2
        border.color: Kirigami.Theme.highlightColor
    }
    Kirigami.Icon {
        objectName: "tabDropAdds"
        visible: root.dropAdds
        source: "list-add"
        width: Kirigami.Units.iconSizes.small
        height: width
        anchors.top: parent.top
        anchors.right: parent.right
    }

    Accessible.name: root.label
    Accessible.role: Accessible.Button
}
