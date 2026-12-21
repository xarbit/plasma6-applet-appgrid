/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    A vertically-scrolling pane: a Flickable with an auto-hiding overlay
    scroll bar (OverlayScrollBar), wrapping a margined ColumnLayout. Child
    objects declared inside go into the column.
*/

import QtQuick
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.plasma.components as PlasmaComponents

import "../js/constants.js" as Const
import "../js/gridnav.js" as GridNav

Flickable {
    id: pane
    // Touch flick tuning shared with the app grids (#234).
    maximumFlickVelocity: Const.FLICK_MAX_VELOCITY
    flickDeceleration: Const.FLICK_DECELERATION

    default property alias content: column.data

    required property bool showScrollbars

    readonly property real _margin: Kirigami.Units.largeSpacing * 2

    contentWidth: width
    contentHeight: column.implicitHeight + _margin * 2
    clip: true
    boundsBehavior: Flickable.StopAtBounds
    PlasmaComponents.ScrollBar.vertical: OverlayScrollBar { showScrollbars: pane.showScrollbars }

    Kirigami.WheelHandler { target: pane }

    // Keyboard: the arrows and page keys scroll; Up at the top, or typing,
    // goes back to @p returnFocusTo, the search field (review 2026-12-13,
    // F1-05: the ? and i: pages took no keys).
    property Item returnFocusTo: null
    // It stands below: Down at the end goes back to it, too (#221).
    property bool fieldBelow: false
    readonly property real _keyStep: Kirigami.Units.gridUnit * 2
    function _scrollBy(dy) {
        contentY = Math.max(0, Math.min(contentHeight - height, contentY + dy))
    }
    Keys.onPressed: function(event) {
        switch (event.key) {
        case Qt.Key_Down:
            if (fieldBelow && atYEnd && returnFocusTo)
                returnFocusTo.forceActiveFocus()
            else
                _scrollBy(_keyStep)
            break
        case Qt.Key_PageDown: _scrollBy(height); break
        case Qt.Key_PageUp: _scrollBy(-height); break
        case Qt.Key_Home: contentY = 0; break
        case Qt.Key_End: _scrollBy(contentHeight); break
        case Qt.Key_Up:
            if (contentY <= 0 && returnFocusTo)
                returnFocusTo.forceActiveFocus()
            else
                _scrollBy(-_keyStep)
            break
        default:
            event.accepted = GridNav.typeIntoField(event, returnFocusTo)
            return
        }
        event.accepted = true
    }

    // The page itself has the keys: seen, as on a button.
    Rectangle {
        objectName: "focusFrame"
        parent: pane
        anchors.fill: parent
        visible: pane.activeFocus
        color: "transparent"
        radius: Kirigami.Units.cornerRadius
        border.width: 1
        border.color: Kirigami.Theme.focusColor
    }

    ColumnLayout {
        id: column
        x: pane._margin
        y: pane._margin
        width: pane.width - pane._margin * 2
        spacing: 0
    }
}
