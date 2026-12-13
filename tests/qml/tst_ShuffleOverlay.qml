/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    The icon shuffle's flight ends with the swap; its length follows
    Plasma's animation speed (Kirigami.Units.longDuration).
*/

import QtQuick
import QtTest

TestCase {
    id: testCase
    name: "ShuffleOverlay"
    when: windowShown
    width: 400
    height: 400

    SignalSpy { id: landedSpy; signalName: "swapFinished" }

    function test_flightLandsTheSwap() {
        var c = Qt.createComponent("../../package/contents/ui/widgets/ShuffleOverlay.qml")
        verify(c.status === Component.Ready, c.errorString())
        var o = createTemporaryObject(c, testCase, { width: 400, height: 400 })
        landedSpy.target = o
        landedSpy.clear()
        o.startAnim(0, 0, 200, 0, "kate", "dolphin", 1, 3)
        landedSpy.wait(5000)
        compare(landedSpy.signalArguments[0][0], 1)
        compare(landedSpy.signalArguments[0][1], 3)
    }
}
