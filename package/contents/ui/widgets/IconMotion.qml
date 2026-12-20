/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    How a cell's icon moves - an app's (AppIcon) and a folder's tile
    (FolderCell) alike.

    State: the configured hover animation (hoverAnimation, the
    Const.HoverAnimation values) and whether the pointer is over the cell
    (hovered). Actions: play() runs the configured animation once
    (shake-on-open; Grow pops); hoverEntered() is the pointer arriving - it
    plays every animation but Grow, which follows hovered alone; bounce()
    acknowledges an action (a favourite toggle, a touch pick-up).

    The rule that keeps it sharp at a fractional scale: whatever lasts - the
    Grow hover held while the pointer stays - is drawn at the size it is
    shown, never a scaled texture (#227). So the grow factor is only exposed
    (grow), and the owner sizes its content by it; only the moments that
    pass (a shake, a pop, a bounce, a spin) move the target by scale and
    rotation, and each ends where it began. The animations are built on
    first use, not once per cell when a screenful opens.

    The Shuffle is chosen here too, and asked of the owner
    (shuffleRequested): it swaps app icons between cells, which the panel's
    IconShuffle does. A folder tile asks nobody.
*/

pragma ComponentBehavior: Bound

import QtQuick
import org.kde.kirigami as Kirigami

import "../js/constants.js" as Const
import "../js/motion.js" as Motion

Item {
    id: root

    // Plasma's animation speed, within bounds (QA9): every duration below is
    // its length at the default speed, times this (review 2026-12-13,
    // F22-GLM).
    readonly property real speed: Motion.iconScale(Kirigami.Units.longDuration, ownSpeed)
    // At AppGrid's own speed, not Plasma's (none still with animations off).
    property bool ownSpeed: false

    // What the moments that pass move (scale, rotation).
    required property Item target
    property int hoverAnimation: Const.HoverAnimation.None
    property bool hovered: false

    // How much the Grow hover enlarges the content.
    readonly property real growFactor: 1.3
    readonly property bool _grown: hovered && hoverAnimation === Const.HoverAnimation.Grow
    // The factor to size the content by: 1 at rest, growFactor grown,
    // animated between. Read it; it follows hovered.
    property real grow: _grown ? growFactor : 1.0
    Behavior on grow {
        enabled: Motion.on(Kirigami.Units.longDuration)
        // In quick with a little overshoot, out a touch slower.
        NumberAnimation {
            duration: (root._grown ? Motion.GROW_IN : Motion.GROW_OUT) * root.speed
            easing.type: root._grown ? Easing.OutBack : Easing.InOutQuad
        }
    }

    // The Shuffle was chosen: it swaps icons between cells, which the owner's
    // grid does (IconShuffle) - here it is only asked for.
    signal shuffleRequested()

    // The configured moment, once: on a hover, on open. The one place an
    // icon's moments are chosen, the Shuffle too.
    function play() {
        if (!Motion.on(Kirigami.Units.longDuration))
            return
        switch (hoverAnimation) {
        case Const.HoverAnimation.Shuffle:
            shuffleRequested()
            break
        case Const.HoverAnimation.Shake:
            _motion().shake.restart()
            break
        case Const.HoverAnimation.Grow:
            // Held while hovered; on open it pops once.
            if (!hovered)
                _motion().pop.restart()
            break
        case Const.HoverAnimation.Bounce:
            _motion().bounce.restart()
            break
        case Const.HoverAnimation.Spin:
            _motion().spin.restart()
            break
        }
    }

    function bounce() {
        if (Motion.on(Kirigami.Units.longDuration))
            _motion().toggleBounce.restart()
    }

    // The pointer arrived. Grow is left to hovered: playing it from here
    // raced the hovered binding and could pop it by scale instead.
    function hoverEntered() {
        if (hoverAnimation !== Const.HoverAnimation.Grow)
            play()
    }

    // The animations, built the first time one is needed.
    function _motion() {
        motionLoader.active = true
        return motionLoader.item as Moments
    }

    // The moments that pass. Each ends where it started (scale 1, rotation 0).
    component Moments: QtObject {
        readonly property SequentialAnimation shake: SequentialAnimation {
            NumberAnimation { target: root.target; property: "rotation"; from: 0; to: 8; duration: 50 * root.speed; easing.type: Easing.InOutQuad }
            NumberAnimation { target: root.target; property: "rotation"; to: -7; duration: 90 * root.speed; easing.type: Easing.InOutQuad }
            NumberAnimation { target: root.target; property: "rotation"; to: 5; duration: 80 * root.speed; easing.type: Easing.InOutQuad }
            NumberAnimation { target: root.target; property: "rotation"; to: -3; duration: 70 * root.speed; easing.type: Easing.InOutQuad }
            NumberAnimation { target: root.target; property: "rotation"; to: 2; duration: 60 * root.speed; easing.type: Easing.InOutQuad }
            NumberAnimation { target: root.target; property: "rotation"; to: 0; duration: 50 * root.speed; easing.type: Easing.OutQuad }
        }
        readonly property SequentialAnimation pop: SequentialAnimation {
            NumberAnimation { target: root.target; property: "scale"; from: 1.0; to: 1.2; duration: 150 * root.speed; easing.type: Easing.OutBack }
            NumberAnimation { target: root.target; property: "scale"; to: 1.0; duration: 200 * root.speed; easing.type: Easing.InOutQuad }
        }
        readonly property SequentialAnimation bounce: SequentialAnimation {
            NumberAnimation { target: root.target; property: "scale"; from: 1.0; to: 0.85; duration: 80 * root.speed; easing.type: Easing.InQuad }
            NumberAnimation { target: root.target; property: "scale"; to: 1.15; duration: 120 * root.speed; easing.type: Easing.OutQuad }
            NumberAnimation { target: root.target; property: "scale"; to: 0.95; duration: 100 * root.speed; easing.type: Easing.InOutQuad }
            NumberAnimation { target: root.target; property: "scale"; to: 1.0; duration: 100 * root.speed; easing.type: Easing.OutQuad }
        }
        readonly property SequentialAnimation spin: SequentialAnimation {
            NumberAnimation { target: root.target; property: "rotation"; from: 0; to: 360; duration: 400 * root.speed; easing.type: Easing.InOutCubic }
            PropertyAction { target: root.target; property: "rotation"; value: 0 }
        }
        readonly property SequentialAnimation toggleBounce: SequentialAnimation {
            NumberAnimation { target: root.target; property: "scale"; from: 1.0; to: 1.2; duration: 110 * root.speed; easing.type: Easing.OutQuad }
            NumberAnimation { target: root.target; property: "scale"; to: 1.0; duration: 180 * root.speed; easing.type: Easing.OutBounce }
        }
    }

    Loader {
        id: motionLoader
        objectName: "motion"
        active: false
        sourceComponent: Moments {}
    }
}
