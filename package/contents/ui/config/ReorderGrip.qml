/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    The handle a row of a settings list is moved by: dragged, or with Up and
    Down while it has the focus. The order is the list's OrderModel; moved()
    says that it changed - once a drag is let go, not at each row passed.
*/

import QtQuick

import org.kde.kirigami as Kirigami

FocusScope {
    id: grip

    required property OrderModel order
    // The row's key, place and name.
    required property string key
    required property int row
    required property string label
    // What moves, and the view it is in.
    required property Item listItem
    required property ListView listView
    signal moved()

    function _moveBy(step) {
        if (order.moveBy(key, step))
            moved()
    }

    implicitWidth: handle.implicitWidth
    implicitHeight: handle.implicitHeight
    activeFocusOnTab: true
    Accessible.role: Accessible.Button
    Accessible.name: i18ndc("dev.xarbit.appgrid", "@action:button %1 is a list row's name", "Reorder %1", label)
    // With its place, which a screen reader reads anew as it moves.
    Accessible.description: i18ndc("dev.xarbit.appgrid", "@info:whatsthis %1 is a row's place in a list of %2", "%1 of %2. Up and Down move it.", row + 1, order.count)
    Keys.onUpPressed: _moveBy(-1)
    Keys.onDownPressed: _moveBy(1)

    Rectangle {
        anchors.fill: parent
        anchors.margins: -Kirigami.Units.smallSpacing / 2
        visible: grip.activeFocus
        radius: Kirigami.Units.cornerRadius
        color: "transparent"
        border.width: 1
        border.color: Kirigami.Theme.focusColor
    }
    Kirigami.ListItemDragHandle {
        id: handle
        readonly property int index: grip.row
        listItem: grip.listItem
        listView: grip.listView
        onMoveRequested: (oldIndex, newIndex) => grip.order.move(oldIndex, newIndex, 1)
        onDropped: grip.moved()
    }
    // Dragged to the list's edge it is the first row, or the last: the handle
    // goes by the dragged row's middle, which never gets over a lower row
    // there (the line of PlacementList).
    Connections {
        target: grip.listItem
        enabled: handle.dragActive
        function onYChanged() {
            const last = grip.order.count - 1
            if (grip.listItem.y <= 0 && grip.row > 0)
                grip.order.move(grip.row, 0, 1)
            else if (grip.listItem.y >= grip.listView.height - grip.listItem.height && grip.row < last)
                grip.order.move(grip.row, last, 1)
        }
    }
}
