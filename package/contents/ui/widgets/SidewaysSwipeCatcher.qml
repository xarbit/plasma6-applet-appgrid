/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Takes a sideways touchpad scroll where nothing else does and hands it to
    the open folder's swipe back (SwipeBack.takeWheel). Up-and-down scrolls
    pass by. Put it over the area to cover, under the content: the panel has
    one, and the daemon's window one more over its frame's padding, where
    the panel ends - a swipe near the window's edge did nothing there (QA
    2026-12-14, QA8).
*/

import QtQuick

Item {
    id: catcher

    // The swipe to feed (null: no folder open, nothing taken).
    property SwipeBack swipe: null

    WheelHandler {
        target: null
        // Sideways scrolls only (the default is up and down).
        orientation: Qt.Horizontal
        onWheel: event => {
            const swipe = catcher.swipe
            event.accepted = !!swipe && swipe.takeWheel(event.pixelDelta, event.angleDelta)
        }
    }
}
