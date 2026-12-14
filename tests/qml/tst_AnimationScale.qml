/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    How animations follow Plasma's speed (Kirigami's longDuration: 200 ms at
    the default, 0 with animations off). The moves keep Plasma's factor; an
    icon's moment keeps within half to twice the default, so the fastest
    settings do not make it invisible nor the slowest a crawl, and with
    animations off it is none (QA 2026-12-14, QA9).
*/

import QtQuick
import QtTest

import "../../package/contents/ui/js/constants.js" as Const

TestCase {
    name: "AnimationScale"

    function test_movesFollowPlasmaFully() {
        compare(Const.animationScale(200), 1)
        compare(Const.animationScale(25), 0.125)
        compare(Const.animationScale(1600), 8)
        compare(Const.animationScale(0), 0)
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
        compare(Const.iconAnimationScale(data.longDuration), data.scale)
    }
}
