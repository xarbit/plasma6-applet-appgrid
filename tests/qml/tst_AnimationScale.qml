/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    How animations follow Plasma's speed (js/motion.js, the one place) (Kirigami's longDuration: 200 ms at
    the default, 0 with animations off). The moves keep Plasma's factor; an
    icon's moment keeps within half to twice the default, so the fastest
    settings do not make it invisible nor the slowest a crawl, and with
    animations off it is none (QA 2026-12-14, QA9).
*/

import QtQuick
import QtTest

import "../../package/contents/ui/js/motion.js" as Motion

TestCase {
    name: "AnimationScale"

    function test_movesFollowPlasmaFully() {
        compare(Motion.scale(200), 1)
        compare(Motion.scale(25), 0.125)
        compare(Motion.scale(1600), 8)
        compare(Motion.scale(0), 0)
    }

    function test_iconMomentsStayWithinBounds_data() {
        return [
            { tag: "default", longDuration: 200, scale: 1 },
            { tag: "a little faster", longDuration: 150, scale: 0.75 },
            { tag: "much faster", longDuration: 25, scale: 0.5 },
            { tag: "a little slower", longDuration: 300, scale: 1.5 },
            { tag: "much slower", longDuration: 1600, scale: 2 },
            { tag: "animations off", longDuration: 0, scale: 0 },
        ]
    }
    function test_iconMomentsStayWithinBounds(data) {
        compare(Motion.iconScale(data.longDuration), data.scale)
        compare(Motion.icon(100, data.longDuration), Math.round(100 * data.scale))
    }

    // "Own speed": an icon's moment at AppGrid's default whatever Plasma's
    // speed - and none, still, with Plasma's animations off.
    function test_iconMomentsAtTheirOwnSpeed_data() {
        return [
            { tag: "much faster", longDuration: 25, scale: 1 },
            { tag: "default", longDuration: 200, scale: 1 },
            { tag: "much slower", longDuration: 1600, scale: 1 },
            { tag: "animations off", longDuration: 0, scale: 0 },
        ]
    }
    function test_iconMomentsAtTheirOwnSpeed(data) {
        compare(Motion.iconScale(data.longDuration, true), data.scale)
        compare(Motion.icon(Motion.SHUFFLE_FLIGHT, data.longDuration, true), Math.round(Motion.SHUFFLE_FLIGHT * data.scale))
    }

    // A page's slide follows Plasma fully; with animations off nothing
    // runs.
    function test_pagesAndOff() {
        compare(Motion.page(Motion.PAGE_SLIDE, 200), 250)
        compare(Motion.page(Motion.PAGE_SLIDE, 400), 500)
        compare(Motion.page(Motion.PAGE_SLIDE, 0), 0)
        verify(Motion.on(200))
        verify(!Motion.on(0))
    }
}
