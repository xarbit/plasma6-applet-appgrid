/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

.pragma library

// The rules every animation's timing follows (QA 2026-12-15): whether
// animations run, and how Plasma's speed scales AppGrid's own durations.
// Plasma's speed comes in as Kirigami.Units.longDuration - 200 ms at the
// default speed, 0 with animations off - which a library cannot read itself.
//
// The durations themselves live with what they move: Kirigami's
// (shortDuration, longDuration) in the shared behaviours (FadeBehavior,
// ScrollBehavior), and an icon's moments - their keyframes, and the
// Shuffle - in IconMotion, the one place for them (review 2026-12-15,
// F31-SO).

// Plasma's animation speed as a factor of the default; a duration written
// for the default, times this, follows the user's setting.
function scale(longDuration) {
    return longDuration / 200
}

// Animations on at all (Plasma's speed above "instant").
function on(longDuration) {
    return longDuration > 0
}

// An icon's moment - a shake, a pop, a bounce, a spin, the Shuffle's
// flight - follows Plasma's speed within bounds: half to twice the default.
// Unbounded, Plasma's fastest settings made a shake a few milliseconds
// nobody saw, and its slowest a crawl; with animations off it is none (QA
// 2026-12-14, QA9). The moves that explain where things go - a page sliding
// out - keep scale().
var ICON_SPEED_MIN = 0.5
var ICON_SPEED_MAX = 2
// @p ownSpeed (the "own speed" setting): at the default speed whatever
// Plasma's - but none with animations off, still.
function iconScale(longDuration, ownSpeed) {
    if (!on(longDuration))
        return 0
    if (ownSpeed)
        return 1
    return Math.min(ICON_SPEED_MAX, Math.max(ICON_SPEED_MIN, scale(longDuration)))
}

// AppGrid's own durations, in ms at the default speed.
// A page sliding out after a swipe, and the next coming in (PageSwipe).
var PAGE_SLIDE = 250
// The Shuffle's two icons flying to each other's place (ShuffleOverlay).
var SHUFFLE_FLIGHT = 350
// The Grow hover: in quick with a little overshoot, out a touch slower.
var GROW_IN = 150
var GROW_OUT = 200

// @p ms at the default speed, as the page moves go: following Plasma.
function page(ms, longDuration) {
    return Math.round(ms * scale(longDuration))
}

// @p ms at the default speed, as an icon's moments go: within bounds.
function icon(ms, longDuration, ownSpeed) {
    return Math.round(ms * iconScale(longDuration, ownSpeed))
}
