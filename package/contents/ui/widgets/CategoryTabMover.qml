/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    The presses on a category tab while tabs move (the menu arranged in
    AppGrid, docs/menu-editing.md): it takes them from the tab's button,
    which is never pressed meanwhile - a drag taken over from the button
    left it pressed, lit as a second selected tab, and a handler above it
    let no click through (the owner's hand tests).

      * the mouse: a click selects the tab, a drag past the threshold moves
        it along the bar; the strip's Flickable does not scroll.
      * a finger: a tap selects, a swipe flicks the bar (taken by the
        Flickable, as before); a long press lifts the tab - then a drag
        moves it, a release without one opens its menu. The menu waits for
        the release: open, it would take the touch, and the drag with it.

    The tab (`tab`) says what happens: activate(), contextMenuRequested,
    and moveStarted / moveUpdated / moveRequested with its middle in the
    row's x (as the pointer puts it; the strip adds its own scrolling), or
    moveCanceled - for the strip to make room, scroll at its edges and
    place it.
*/

import QtQuick

MouseArea {
    id: mover

    // The CategoryTabButton it serves. var, not the type: the button holds
    // this, so naming it here would make the types circular.
    required property var tab

    anchors.fill: parent
    acceptedButtons: Qt.LeftButton

    // A finger held still long enough: the tab is lifted.
    property bool lifted: false
    // Dragged past the threshold: the tab follows by dx.
    property bool moving: false
    property real dx: 0
    property real _pressX: 0
    property bool _byMouse: false
    readonly property real _middle: tab.x + tab.width / 2

    // The mouse at once, a finger once lifted: the Flickable may not take
    // the press over to scroll. Before that a swipe is the Flickable's.
    preventStealing: _byMouse || lifted

    function _end() {
        moving = false
        lifted = false
        dx = 0
    }

    onPressed: mouse => {
        _byMouse = mouse.source === Qt.MouseEventNotSynthesized
        _pressX = mapToItem(null, mouse.x, mouse.y).x
        _end()
    }
    onPressAndHold: {
        if (!_byMouse && !moving)
            lifted = true
    }
    onPositionChanged: mouse => {
        dx = mapToItem(null, mouse.x, mouse.y).x - _pressX
        if (!moving && (_byMouse || lifted) && Math.abs(dx) >= Application.styleHints.startDragDistance) {
            moving = true
            tab.moveStarted(tab.modelData, tab.index, tab.width, _middle)
        }
        if (moving)
            tab.moveUpdated(_middle + dx)
    }
    onReleased: {
        if (moving)
            tab.moveRequested(tab.modelData, _middle + dx)
        else if (lifted)
            tab.contextMenuRequested(tab.modelData)
        else if (containsMouse)
            tab.activate()
        _end()
    }
    // Taken away mid-drag: back where it was, the room closed.
    onCanceled: {
        if (moving)
            tab.moveCanceled()
        _end()
    }
}
