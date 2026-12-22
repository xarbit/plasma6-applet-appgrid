/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    AppIcon, the app's icon in a grid cell: what lasts is drawn at its size
    (the Grow hover grows the icon, never scales it, #227), what passes ends
    where it began (scale 1, rotation 0), the markers replace or dim it, and
    no animation object exists until one is played.
*/

import QtQuick
import QtQuick.Window
import QtTest

import "../../package/contents/ui/widgets"
import "../../package/contents/ui/js/constants.js" as Const

TestCase {
    id: testCase
    name: "AppIcon"
    when: windowShown

    // TestCase itself is not visible: a window of its own, so visibility
    // means what it does on screen.
    Window {
        width: 120
        height: 120
        visible: true
        Item {
            id: stage
            anchors.fill: parent
        }
    }

    Component {
        id: iconComponent
        AppIcon {
            width: 48
            height: 48
            source: "user-trash"
        }
    }

    function make(props) {
        return createTemporaryObject(iconComponent, stage, props || {})
    }

    function test_growHoverGrowsWithoutScaling() {
        var icon = make({ hoverAnimation: Const.HoverAnimation.Grow })
        var drawn = findChild(icon, "icon")
        icon.hovered = true
        tryCompare(drawn, "grow", findChild(icon, "iconMotion").growFactor, 2000)
        compare(drawn.scale, 1)
        icon.hovered = false
        tryCompare(drawn, "grow", 1.0, 2000)
        compare(drawn.scale, 1)
    }

    function test_onlyGrowGrowsOnHover_data() {
        return [
            { tag: "none", anim: Const.HoverAnimation.None },
            { tag: "shake", anim: Const.HoverAnimation.Shake },
            { tag: "bounce", anim: Const.HoverAnimation.Bounce },
            { tag: "spin", anim: Const.HoverAnimation.Spin },
            { tag: "shuffle", anim: Const.HoverAnimation.Shuffle },
        ]
    }
    function test_onlyGrowGrowsOnHover(data) {
        var icon = make({ hoverAnimation: data.anim })
        icon.hovered = true
        wait(250)
        compare(findChild(icon, "icon").grow, 1.0)
    }

    function test_whatPassesEndsWhereItBegan_data() {
        return [
            { tag: "shake", anim: Const.HoverAnimation.Shake },
            { tag: "grow, not hovered", anim: Const.HoverAnimation.Grow },
            { tag: "bounce", anim: Const.HoverAnimation.Bounce },
            { tag: "spin", anim: Const.HoverAnimation.Spin },
        ]
    }
    function test_whatPassesEndsWhereItBegan(data) {
        var icon = make({ hoverAnimation: data.anim })
        var drawn = findChild(icon, "icon")
        icon.play()
        // It moves...
        tryVerify(function() { return drawn.scale !== 1 || drawn.rotation !== 0 }, 1000)
        // ...and comes back.
        tryVerify(function() { return drawn.scale === 1 && drawn.rotation === 0 }, 2000)
        icon.bounce()
        tryVerify(function() { return drawn.scale !== 1 }, 1000)
        tryVerify(function() { return drawn.scale === 1 }, 2000)
    }

    // IconMotion is the one place a moment is chosen (QA 2026-12-15): the
    // Shuffle is asked of the owner on a hover and on open, and nothing
    // else moves; any other animation asks no Shuffle.
    SignalSpy { id: shuffleSpy; signalName: "shuffleRequested" }
    function test_theShuffleIsChosenHereAndAskedOfTheOwner_data() {
        return [
            { tag: "shuffle", anim: Const.HoverAnimation.Shuffle, asks: 2 },
            { tag: "shake", anim: Const.HoverAnimation.Shake, asks: 0 },
            { tag: "none", anim: Const.HoverAnimation.None, asks: 0 },
        ]
    }
    function test_theShuffleIsChosenHereAndAskedOfTheOwner(data) {
        var icon = make({ hoverAnimation: data.anim })
        shuffleSpy.target = icon
        shuffleSpy.clear()
        icon.play()
        icon.hoverEntered()
        compare(shuffleSpy.count, data.asks)
        if (data.asks > 0)
            compare(findChild(icon, "motion").active, false, "the Shuffle moves nothing here")
    }

    function test_noAnimationUntilOnePlays() {
        var icon = make({ hoverAnimation: Const.HoverAnimation.Shake })
        var motion = findChild(icon, "motion")
        compare(motion.active, false)
        icon.hovered = true // hovering alone builds nothing: the cell calls play()
        compare(motion.active, false)
        icon.play()
        compare(motion.active, true)
    }

    function test_markers_data() {
        return [
            { tag: "none", marker: AppIcon.Marker.None, opacity: 1.0, remove: false, fold: false },
            { tag: "remove", marker: AppIcon.Marker.Remove, opacity: 0.25, remove: true, fold: false },
            { tag: "fold target", marker: AppIcon.Marker.FoldTarget, opacity: 0, remove: false, fold: true },
        ]
    }
    function test_markers(data) {
        var icon = make({ marker: data.marker })
        compare(findChild(icon, "icon").opacity, data.opacity)
        // One marker at a time, built only then.
        const marker = findChild(icon, "marker")
        compare(marker.active, data.remove || data.fold)
        compare(marker.item?.objectName ?? "", data.remove ? "removeMarker" : data.fold ? "foldMarker" : "")
    }

    // The pointer arriving never pops Grow by scale: Grow follows hovered,
    // and the hover entry plays the other animations only. (It raced the
    // hovered binding and could pop it.)
    function test_hoverEntryLeavesGrowToHovered() {
        const icon = make({ hoverAnimation: Const.HoverAnimation.Grow })
        const drawn = findChild(icon, "icon")
        icon.hoverEntered()
        wait(250)
        compare(drawn.scale, 1)
        compare(findChild(icon, "motion").active, false, "nothing played")
        const shaking = make({ hoverAnimation: Const.HoverAnimation.Shake })
        shaking.hoverEntered()
        tryVerify(() => findChild(shaking, "icon").rotation !== 0, 1000)
    }
}
