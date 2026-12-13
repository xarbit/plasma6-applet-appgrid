/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

import QtQuick

IconAnimBase {
    id: root

    function start() {
        // One-shot bounce for shake-on-open
        if (!hovered)
            bounceAnim.start()
    }

    // One-shot bounce (used by shake-on-open)
    SequentialAnimation {
        id: bounceAnim
        NumberAnimation { target: root.target; property: "scale"; from: 1.0; to: 1.2; duration: 150; easing.type: Easing.OutBack }
        NumberAnimation { target: root.target; property: "scale"; from: 1.2; to: 1.0; duration: 200; easing.type: Easing.InOutQuad }
    }

    // Persistent hover growth. The icon is drawn at the larger size
    // (ShadowedIcon.grow), not scaled up, so it stays sharp (#227).
    NumberAnimation {
        id: growIn
        target: root.target; property: "grow"
        to: 1.3; duration: 150; easing.type: Easing.OutBack
    }
    NumberAnimation {
        id: growOut
        target: root.target; property: "grow"
        to: 1.0; duration: 200; easing.type: Easing.InOutQuad
    }

    onHoveredChanged: {
        if (!target) return
        bounceAnim.stop()
        if (hovered) {
            growOut.stop()
            growIn.start()
        } else {
            growIn.stop()
            growOut.start()
        }
    }
}
