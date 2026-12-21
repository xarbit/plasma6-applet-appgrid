/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    How far a wheel event goes, in pixels.
*/
.pragma library

// A touchpad says its pixels; a wheel says 120 for a notch, which is made
// about three lines of text.
var PIXELS_PER_ANGLE = 0.5;

function pixels(pixelDelta, angleDelta) {
    return Qt.point(pixelDelta.x !== 0 ? pixelDelta.x : angleDelta.x * PIXELS_PER_ANGLE,
                    pixelDelta.y !== 0 ? pixelDelta.y : angleDelta.y * PIXELS_PER_ANGLE);
}
