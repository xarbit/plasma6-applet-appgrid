/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Coverage for scale.js - the Size-preset scale of text and spacing. Pins
    the per-preset curve (so a tweak is a deliberate table edit) and the
    #167 rule: text size holds at 1.0 when pinned independently.
*/

import QtQuick
import QtTest
import "../../package/contents/ui/js/scale.js" as Scale

TestCase {
    name: "Scale"

    // --- textScale: the curve, unless pinned independently (#167) ---

    function test_textScaleFollowsPresetWhenNotIndependent() {
        compare(Scale.textScale(0, false), 0.80)   // Small
        compare(Scale.textScale(1, false), 0.90)   // Medium
        compare(Scale.textScale(2, false), 1.00)   // Large
    }

    function test_textScaleClampsOutOfRange() {
        compare(Scale.textScale(-1, false), 0.80)
        compare(Scale.textScale(5, false), 1.00)
    }

    // A non-integer preset rounds to the nearest row before lookup.
    function test_textScaleRoundsNonInteger() {
        compare(Scale.textScale(0.6, false), 0.90)   // rounds to 1 (Medium)
        compare(Scale.textScale(1.4, false), 0.90)   // rounds to 1 (Medium)
    }

    function test_textScalePinnedToOneWhenIndependent() {
        compare(Scale.textScale(0, true), 1.00)
        compare(Scale.textScale(1, true), 1.00)
        compare(Scale.textScale(2, true), 1.00)
    }
}
