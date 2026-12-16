/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Coverage for IconShuffle.qml, the one Shuffle of every grid (QA
    2026-12-15, QA13): a shuffle swaps an app cell's icon with another app
    cell's shown in the same scrolling view - never one scrolled out of it,
    hidden, or in another view - at once without an overlay or once the
    overlay's flight lands. A cell given another app drops its swapped icon;
    clear() undoes every swap.
*/

import QtQuick
import QtQuick.Window
import QtTest

import "../../package/contents/ui/controllers"
import "../../package/contents/ui/widgets"

TestCase {
    id: testCase
    name: "IconShuffle"
    width: 600
    height: 400
    when: windowShown

    CellStyle { id: look }

    Window {
        width: 600
        height: 400
        visible: true
        // One view: two cells shown, one scrolled out of it.
        Flickable {
            id: view
            width: 300
            height: 120
            contentWidth: 800
            contentHeight: 120
            AppIconDelegate { id: kate; x: 0; width: 100; height: 100; cellStyle: look; appIcon: "kate"; storageId: "kate" }
            AppIconDelegate { id: gimp; x: 120; width: 100; height: 100; cellStyle: look; appIcon: "gimp"; storageId: "gimp" }
            AppIconDelegate { id: away; x: 500; width: 100; height: 100; cellStyle: look; appIcon: "away"; storageId: "away" }
        }
        // Another view, over the first: its cell lies in the first view's
        // rect, yet is not in it.
        Flickable {
            y: 10
            width: 300
            height: 120
            AppIconDelegate { id: other; width: 100; height: 100; cellStyle: look; appIcon: "other"; storageId: "other" }
        }
    }

    Item {
        id: overlayStub
        property var flights: []
        signal swapFinished(var fromCell, var toCell, var fromIcon, var toIcon)
        function startAnim(fx, fy, tx, ty, fromIcon, toIcon, fromCell, toCell) {
            flights.push([fromCell, toCell, fromIcon, toIcon])
        }
    }

    function init() {
        look.shuffle.overlay = null
        look.shuffle.clear()
        gimp.visible = true
    }

    function test_onlyTheCellsShownInTheSameView() {
        compare(look.shuffle.candidatesFor(kate), [gimp])
        compare(look.shuffle.candidatesFor(other), [], "alone in its view")
        gimp.visible = false
        compare(look.shuffle.candidatesFor(kate), [], "a hidden cell is not shown")
    }

    // A cell that goes is no partner any more; one register is one entry
    // (review 2026-12-15, E4-SO: the list changes in place).
    function test_aGoneCellIsNoCandidate() {
        look.shuffle.register(gimp)
        look.shuffle.unregister(gimp)
        compare(look.shuffle.candidatesFor(kate), [])
        look.shuffle.register(gimp)
        compare(look.shuffle.candidatesFor(kate), [gimp])
    }

    function test_swapsAtOnceWithoutAnOverlay() {
        look.shuffle.shuffle(kate)
        compare(kate.displayIcon, "gimp")
        compare(gimp.displayIcon, "kate")
        look.shuffle.shuffle(kate)
        compare(kate.displayIcon, "kate", "a second shuffle swaps the shown icons back")
        look.shuffle.shuffle(kate)
        look.shuffle.clear()
        compare(kate.displayIcon, "")
        compare(gimp.displayIcon, "")
    }

    // A reused delegate, a changed row: the cell shows its new app's icon.
    function test_anotherAppDropsTheSwappedIcon() {
        look.shuffle.shuffle(kate)
        compare(kate.displayIcon, "gimp")
        kate.appIcon = "dolphin"
        compare(kate.displayIcon, "")
        kate.appIcon = "kate"
        look.shuffle.shuffle(gimp)
        gimp.storageId = "gimp2"
        compare(gimp.displayIcon, "")
        gimp.storageId = "gimp"
    }

    function test_overlayFlightLandsTheSwap() {
        overlayStub.flights = []
        look.shuffle.overlay = overlayStub
        look.shuffle.shuffle(gimp)
        compare(overlayStub.flights.length, 1)
        compare(gimp.displayIcon, "", "nothing swapped while flying")
        const f = overlayStub.flights[0]
        overlayStub.swapFinished(f[0], f[1], f[2], f[3])
        compare(gimp.displayIcon, "kate")
        compare(kate.displayIcon, "gimp")
    }

    // A cell gone with its view during the flight: no swap lands on it.
    Component {
        id: cellComponent
        AppIconDelegate { width: 100; height: 100; cellStyle: look; appIcon: "brief"; storageId: "brief" }
    }
    function test_aCellGoneDuringTheFlightTakesNoSwap() {
        overlayStub.flights = []
        look.shuffle.overlay = overlayStub
        const brief = cellComponent.createObject(view.contentItem, { x: 180 })
        tryVerify(() => look.shuffle.candidatesFor(kate).indexOf(brief) >= 0)
        brief.destroy()
        wait(0)
        overlayStub.swapFinished(kate, brief, "kate", "brief")
        compare(kate.displayIcon, "", "no half swap")
    }

    // The real overlay: a flight ends with the swap of the two cells.
    SignalSpy { id: landedSpy; signalName: "swapFinished" }
    function test_realOverlayLandsTheSwap() {
        const c = Qt.createComponent("../../package/contents/ui/widgets/ShuffleOverlay.qml")
        verify(c.status === Component.Ready, c.errorString())
        const o = createTemporaryObject(c, testCase, { width: 400, height: 400 })
        landedSpy.target = o
        landedSpy.clear()
        look.shuffle.overlay = o
        look.shuffle.shuffle(kate)
        landedSpy.wait(5000)
        compare(landedSpy.signalArguments[0][0], kate)
        compare(landedSpy.signalArguments[0][1], gimp)
        compare(kate.displayIcon, "gimp")
    }
}
