/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    The handle a row of a settings list is moved by: dragged, or with Up and
    Down while it has the focus. The order is the list's OrderModel; moved()
    says that it changed - once a drag is let go, not at each row passed.

    Not Kirigami.ListItemDragHandle, which is for rows of one height: it asks
    which row lies under the dragged one's middle. That never gets over a low
    row at the list's end, and finds the others where they still slide to -
    a bar did not get past PlacementList's line (owner, 2026-12-21).
*/

import QtQuick
import QtQuick.Controls as QQC2

import org.kde.kirigami as Kirigami

FocusScope {
    id: grip

    required property OrderModel order
    // The row's key, place and name.
    required property string key
    required property int row
    required property string label
    // What moves, a child of its delegate, and the view it is in.
    required property Item listItem
    required property ListView listView
    signal moved()

    // Told to who came by keyboard - a press gives no focus - until the first
    // move: then it is in the way.
    property bool _told: false
    onActiveFocusChanged: _told = false
    function _moveBy(step) {
        _told = true
        if (order.moveBy(key, step))
            moved()
    }

    // --- dragging ---

    // Where the dragged row's top is, in the view.
    property real _top: 0
    // The rows' heights by key, and the order, as the drag began.
    property var _heights: ({})
    property string _before: ""

    // The dragged row past the middle of the next one with its edge: they
    // change places.
    function _follow() {
        const keys = order.keys()
        const at = keys.indexOf(key)
        const slotTop = keys.slice(0, at).reduce((sum, other) => sum + _heights[other], 0)
        let to = at
        for (let foot = slotTop; to + 1 < keys.length && _top >= foot + _heights[keys[to + 1]] / 2; ++to)
            foot += _heights[keys[to + 1]]
        for (let head = slotTop; to > 0 && to <= at && _top <= head - _heights[keys[to - 1]] / 2; --to)
            head -= _heights[keys[to - 1]]
        if (to !== at)
            order.move(at, to, 1)
    }

    implicitWidth: Kirigami.Units.iconSizes.smallMedium
    implicitHeight: implicitWidth
    activeFocusOnTab: true
    Accessible.role: Accessible.Button
    Accessible.name: i18ndc("dev.xarbit.appgrid", "@action:button %1 is a list row's name", "Reorder %1", label)
    // With its place, which a screen reader reads anew as it moves.
    Accessible.description: i18ndc("dev.xarbit.appgrid", "@info:whatsthis %1 is a row's place in a list of %2", "%1 of %2. Up and Down move it.", row + 1, order.count)
    Keys.onUpPressed: _moveBy(-1)
    Keys.onDownPressed: _moveBy(1)

    QQC2.ToolTip.text: i18nd("dev.xarbit.appgrid", "Drag to move, or press Up and Down")
    QQC2.ToolTip.visible: (mouse.containsMouse && !mouse.pressed) || (activeFocus && !_told)
    QQC2.ToolTip.delay: Kirigami.Units.toolTipDelay

    Rectangle {
        anchors.fill: parent
        anchors.margins: -Kirigami.Units.smallSpacing / 2
        visible: grip.activeFocus
        radius: Kirigami.Units.cornerRadius
        color: "transparent"
        border.width: 1
        border.color: Kirigami.Theme.focusColor
    }
    Kirigami.Icon {
        anchors.fill: parent
        source: "handle-sort"
        opacity: mouse.pressed || mouse.containsMouse ? 1 : 0.6
    }
    MouseArea {
        id: mouse
        objectName: "handle"
        // Where in the row it was taken.
        property real grabbedAt: 0

        anchors.fill: parent
        hoverEnabled: true
        cursorShape: pressed ? Qt.ClosedHandCursor : Qt.OpenHandCursor
        preventStealing: true
        onPressed: event => {
            settle.stop()
            const heights = {}
            grip.order.keys().forEach((key, i) => heights[key] = grip.listView.itemAtIndex(i)?.height ?? 0)
            grip._heights = heights
            grip._before = grip.order.keys().join()
            grabbedAt = mapToItem(grip.listItem, 0, event.y).y
            grip._top = grip.listItem.mapToItem(grip.listView, 0, 0).y
        }
        onPositionChanged: event => {
            if (!pressed)
                return
            const at = mapToItem(grip.listView, 0, event.y).y - grabbedAt
            grip._top = Math.max(0, Math.min(grip.listView.height - grip.listItem.height, at))
            grip._follow()
        }
        onReleased: drop()
        onCanceled: drop()
        function drop() {
            settle.start()
            if (grip.order.keys().join() !== grip._before)
                grip.moved()
        }
    }
    // The closed hand wherever the pointer goes while the row is dragged:
    // Qt takes the cursor of what is under the pointer, and over another
    // row's handle or check box it was that one's (#200).
    MouseArea {
        parent: grip.listView
        anchors.fill: parent
        z: 1000
        visible: mouse.pressed
        acceptedButtons: Qt.NoButton
        cursorShape: Qt.ClosedHandCursor
    }
        // The row stays under the pointer while its place in the list changes.
    Binding {
        when: mouse.pressed
        grip.listItem.y: grip._top - (grip.listItem.parent?.y ?? 0)
        grip.listItem.parent.z: 1
    }
    NumberAnimation {
        id: settle
        target: grip.listItem
        property: "y"
        to: 0
        duration: Kirigami.Units.longDuration
        easing.type: Easing.InOutQuad
    }
}
