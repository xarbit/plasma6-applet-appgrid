/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    A shuffle while another is in flight: the first swap still lands, then
    the second (review 2026-12-14, F33-DS). start() on a running animation
    is a no-op, and the first pair was dropped.
*/

import QtQuick
import QtTest

import "../../package/contents/ui/widgets"

TestCase {
    id: testCase
    name: "ShuffleOverlay"
    width: 400
    height: 400
    when: windowShown

    ShuffleOverlay { id: overlay; anchors.fill: parent }

    // The cells swapped: IconShuffle's app cells, here plain objects.
    QtObject { id: cellA }
    QtObject { id: cellB }
    QtObject { id: cellC }
    QtObject { id: cellD }

    SignalSpy { id: swaps; target: overlay; signalName: "swapFinished" }

    function test_aSecondShuffleKeepsTheFirst() {
        swaps.clear()
        overlay.startAnim(0, 0, 100, 0, "a", "b", cellA, cellB)
        overlay.startAnim(0, 100, 100, 100, "c", "d", cellC, cellD)
        tryCompare(swaps, "count", 2, 5000)
        compare(swaps.signalArguments[0][0], cellA)
        compare(swaps.signalArguments[0][1], cellB)
        compare(swaps.signalArguments[1][0], cellC)
        compare(swaps.signalArguments[1][1], cellD)
    }
}
