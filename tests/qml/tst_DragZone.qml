/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    js/dragzone.js: fold on the icon, reorder past its centre in the
    direction of travel, neutral before it (review 2026-12-13, F26-GLM).
*/

import QtQuick
import QtTest
import "../../package/contents/ui/js/dragzone.js" as DragZone

TestCase {
    name: "DragZone"

    // The target's icon: 100..140 x 100..140, centre (120, 120).
    readonly property var icon: ({ x: 100, y: 100, width: 40, height: 40 })

    function test_onTheIconFolds() {
        compare(DragZone.zone({ x: 120, y: 120 }, icon, 0, 1, 4), DragZone.FOLD)
        compare(DragZone.zone({ x: 101, y: 139 }, icon, -1, 1, 4), DragZone.FOLD, "with no source too")
    }

    // Travelling right (source 0, target 1): past the centre reorders,
    // before it is neutral.
    function test_horizontalTravel() {
        compare(DragZone.zone({ x: 150, y: 120 }, icon, 0, 1, 4), DragZone.REORDER)
        compare(DragZone.zone({ x: 90, y: 120 }, icon, 0, 1, 4), DragZone.NEUTRAL)
    }

    // Travelling down a column (source 1, target 5 with 4 columns): what
    // counts is vertical - beside the icon at its height is not past it
    // (the #200 misread).
    function test_verticalTravel() {
        compare(DragZone.zone({ x: 150, y: 120 }, icon, 1, 5, 4), DragZone.NEUTRAL)
        compare(DragZone.zone({ x: 120, y: 150 }, icon, 1, 5, 4), DragZone.REORDER)
    }

    function test_noSourceOffTheIconIsNeutral() {
        compare(DragZone.zone({ x: 150, y: 120 }, icon, -1, 1, 4), DragZone.NEUTRAL)
    }
}
