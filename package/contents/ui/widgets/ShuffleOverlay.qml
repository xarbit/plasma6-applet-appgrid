/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Animated overlay for the shuffle icon swap effect.
    Two icons fly along arc paths to each other's positions.
*/

import QtQuick
import org.kde.kirigami as Kirigami
import "../js/motion.js" as Motion

Item {
    id: overlay

    property real iconSize: Kirigami.Units.iconSizes.huge
    // The flight at AppGrid's own speed, not Plasma's (Motion.iconScale).
    property bool ownSpeed: false

    // The two cells swapped (IconShuffle's) and the icons they had; var:
    // an icon may be a QIcon (a favourite with no app entry).
    signal swapFinished(var fromCell, var toCell, var fromIcon, var toIcon)

    property var pendingFrom: null
    property var pendingTo: null
    property var pendingFromIcon: ""
    property var pendingToIcon: ""

    // Report the swap in flight once: from the animation's end, or from a
    // new shuffle that cuts it short.
    function _land() {
        flyA.visible = false
        flyB.visible = false
        if (!pendingFrom)
            return
        const from = pendingFrom
        pendingFrom = null
        swapFinished(from, pendingTo, pendingFromIcon, pendingToIcon)
    }

    function startAnim(fromX, fromY, toX, toY, fromIcon, toIcon, fromCell, toCell) {
        // A shuffle while one is in flight: the first swap lands now. start()
        // on a running animation is a no-op, so the first pair was dropped and
        // the second flew to its targets (review 2026-12-14, F33-DS).
        if (flyAnim.running) {
            flyAnim.stop()
            _land()
        }
        pendingFrom = fromCell
        pendingTo = toCell
        pendingFromIcon = fromIcon
        pendingToIcon = toIcon

        flyA.width = iconSize
        flyA.height = iconSize
        flyA.source = fromIcon
        flyA.x = fromX
        flyA.y = fromY
        flyA.visible = true
        flyA.opacity = 0.9

        flyB.width = iconSize
        flyB.height = iconSize
        flyB.source = toIcon
        flyB.x = toX
        flyB.y = toY
        flyB.visible = true
        flyB.opacity = 0.9

        flyAnim.fromX = fromX; flyAnim.fromY = fromY
        flyAnim.toX = toX;     flyAnim.toY = toY
        flyAnim.start()
    }

    Kirigami.Icon {
        id: flyA
        visible: false
        z: 1
    }

    Kirigami.Icon {
        id: flyB
        visible: false
        z: 1
    }

    ParallelAnimation {
        id: flyAnim
        property real fromX: 0
        property real fromY: 0
        property real toX: 0
        property real toY: 0
        readonly property real midY: Math.min(fromY, toY) - overlay.iconSize * 0.6
        // An icon's moment: Plasma's speed within bounds (QA9), instant
        // with animations off.
        readonly property int flight: Motion.icon(Motion.SHUFFLE_FLIGHT, Kirigami.Units.longDuration, overlay.ownSpeed)

        // Icon A flies to B's position via arc
        SequentialAnimation {
            NumberAnimation { target: flyA; property: "x"; from: flyAnim.fromX; to: flyAnim.toX; duration: flyAnim.flight; easing.type: Easing.InOutQuad }
        }
        SequentialAnimation {
            NumberAnimation { target: flyA; property: "y"; from: flyAnim.fromY; to: flyAnim.midY; duration: flyAnim.flight / 2; easing.type: Easing.OutQuad }
            NumberAnimation { target: flyA; property: "y"; from: flyAnim.midY; to: flyAnim.toY; duration: flyAnim.flight / 2; easing.type: Easing.InQuad }
        }

        // Icon B flies to A's position via arc
        SequentialAnimation {
            NumberAnimation { target: flyB; property: "x"; from: flyAnim.toX; to: flyAnim.fromX; duration: flyAnim.flight; easing.type: Easing.InOutQuad }
        }
        SequentialAnimation {
            NumberAnimation { target: flyB; property: "y"; from: flyAnim.toY; to: flyAnim.midY; duration: flyAnim.flight / 2; easing.type: Easing.OutQuad }
            NumberAnimation { target: flyB; property: "y"; from: flyAnim.midY; to: flyAnim.fromY; duration: flyAnim.flight / 2; easing.type: Easing.InQuad }
        }

        onFinished: overlay._land()
    }
}
