/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Takes a sideways touchpad scroll where nothing else does and hands it to
    the open folder's swipe back (PageSwipe.takeWheel). Up-and-down scrolls
    pass by. Put it over the area to cover, under the content: the panel has
    one, and the daemon's window one more over its frame's padding, where
    the panel ends - a swipe near the window's edge did nothing there (QA
    2026-12-14, QA8).
*/

import QtQuick

Item {
    id: catcher

    // The swipe to feed (null: no folder open, nothing taken).
    property PageSwipe swipe: null

    // A MouseArea that takes no button, for its wheel: a WheelHandler let a
    // touchpad's scroll - pixel deltas in phases, a begin without a delta -
    // go by. Not taken, a scroll goes on to what is below.
    MouseArea {
        anchors.fill: parent
        acceptedButtons: Qt.NoButton
        onWheel: wheel => {
            const swipe = catcher.swipe
            wheel.accepted = !!swipe && swipe.takeWheel(wheel.pixelDelta, wheel.angleDelta)
        }
    }
}
