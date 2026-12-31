/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    js/wheel.js: how far a wheel event goes, in pixels.
*/

import QtQuick
import QtTest

import "../../package/contents/ui/js/wheel.js" as Wheel

TestCase {
    name: "Wheel"

    function test_pixels_data() {
        return [
            // A wheel reports angles only: half a pixel for each unit.
            { tag: "a notch", pixel: Qt.point(0, 0), angle: Qt.point(0, -120), expected: Qt.point(0, -60) },
            { tag: "sideways notch", pixel: Qt.point(0, 0), angle: Qt.point(120, 0), expected: Qt.point(60, 0) },
            // A touchpad's own pixels win over its angles.
            { tag: "touchpad", pixel: Qt.point(7, -9), angle: Qt.point(100, 200), expected: Qt.point(7, -9) },
            // Each axis for itself.
            { tag: "mixed", pixel: Qt.point(7, 0), angle: Qt.point(100, 200), expected: Qt.point(7, 100) },
            { tag: "nothing", pixel: Qt.point(0, 0), angle: Qt.point(0, 0), expected: Qt.point(0, 0) }
        ]
    }
    function test_pixels(data) {
        const got = Wheel.pixels(data.pixel, data.angle)
        compare(got.x, data.expected.x)
        compare(got.y, data.expected.y)
    }
}
