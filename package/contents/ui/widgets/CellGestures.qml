/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    How a cell (an app, a folder) answers pointer gestures, the same in every
    grid, so a list of cells scrolls under a finger.

      Mouse, touchpad, stylus  a press moved past a small threshold drags
                               (the handler sits on the cell, below its
                               MouseArea, so a click stays the MouseArea's).
      Touchscreen              a swipe, in any direction, belongs to the view
                               it scrolls: the cell does not take it. A long
                               press picks the cell up (pickedUp): moved
                               then, it drags, and the view can no longer
                               take the finger; released without moving, it
                               asks for the menu (menuRequested).

    The pattern of touch launchers and home screens: reorder needs both axes
    in a grid, so - unlike Kickoff's lists, which drag sideways only - a drag
    on touch starts from a long press, never from a swipe. Clicks, hover and
    the cell's keyboard and accessibility stay with the cell's MouseArea.

    Before a long press the touch drag handler keeps a threshold no swipe
    reaches (32000 px; Qt ignores one above 32767); picked up, it drops to zero and takes the next move, with grab
    permissions the view cannot overrule.
*/

import QtQuick

Item {
    id: root

    // Whether this cell can be dragged at all.
    property bool dragEnabled: true

    // A drag handler went active or inactive: the cell starts or ends its
    // drag (DragSource.beginDrag / endDrag) from it.
    signal dragChanged(DragHandler handler)
    // A touch long press released without moving: the menu, at this point.
    signal menuRequested(point position)

    readonly property bool dragging: pointerDrag.active || touchDrag.active
    // Picked up by a long press, until the finger lifts.
    readonly property bool pickedUp: _pickedUp
    // A finger is on the cell: its long press is the pick-up, not the
    // MouseArea's pressAndHold (Qt synthesizes that one from the touch too).
    readonly property bool touching: touchPoint.active
    property bool _pickedUp: false

    anchors.fill: parent

    // On the cell itself - the parent of its MouseArea, as Qt's handlers sit
    // on the item they act for - not on this item above the MouseArea: there
    // it took every left press first, and the MouseArea never one, so no left
    // click opened an app, by mouse or touchpad (right clicks and touch still
    // worked; test_cellgestures). The touch handlers below stay above the
    // MouseArea: they need the finger before it does.
    DragHandler {
        id: pointerDrag
        objectName: "pointerDrag"
        parent: root.parent
        acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad | PointerDevice.Stylus
        enabled: root.dragEnabled
        target: null
        // Higher than Qt's default: no accidental drags on jittery
        // touchpads and high-DPI scrolling.
        dragThreshold: 16
        onActiveChanged: root.dragChanged(this)
    }

    DragHandler {
        id: touchDrag
        objectName: "touchDrag"
        acceptedDevices: PointerDevice.TouchScreen
        enabled: root.dragEnabled
        target: null
        // Out of reach of any swipe until a long press; then the next move.
        // (Qt caps the threshold at 32767 and ignores a larger one.)
        dragThreshold: root._pickedUp ? 0 : 32000
        grabPermissions: root._pickedUp ? PointerHandler.CanTakeOverFromAnything
                                        : PointerHandler.CanTakeOverFromItems | PointerHandler.CanTakeOverFromHandlersOfDifferentType
                                          | PointerHandler.ApprovesTakeOverByAnything
        onActiveChanged: {
            root.dragChanged(this)
            if (!active)
                root._pickedUp = false
        }
    }

    TapHandler {
        objectName: "touchHold"
        acceptedDevices: PointerDevice.TouchScreen
        // A swipe cancels it (past the drag threshold), so only a finger held
        // still picks the cell up - even one that cannot drag: released, it
        // is the menu.
        onLongPressed: root._pickedUp = true
    }

    // Follows the finger to its lift: the TapHandler above gives up at the
    // first move, which after a pick-up is the drag starting, not a release.
    PointHandler {
        id: touchPoint
        objectName: "touchPoint"
        acceptedDevices: PointerDevice.TouchScreen
        onActiveChanged: {
            if (active || !root._pickedUp)
                return
            // A drag that went on ends itself (touchDrag, above); lifted
            // without one, the menu.
            if (!touchDrag.active)
                root.menuRequested(point.position)
            root._pickedUp = false
        }
    }
}
