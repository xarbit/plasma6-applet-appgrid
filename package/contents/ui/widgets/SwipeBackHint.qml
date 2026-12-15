/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    In an open folder, until the user has gone back by a swipe once: how to
    go back without the back button - swipe toward the start edge, or Esc
    (QA 2026-12-15, QA14). A swipe back, or the close button, puts it away
    for good, in every launcher (LaunchStateStore.swipeBackLearned).

    Placed over the bottom of the folder's grid; the grid keeps room below
    its last row for it (bottomMargin: the hint's room).
*/

import QtQuick
import org.kde.kirigami as Kirigami

Kirigami.InlineMessage {
    id: hint

    // The folder's SwipeBack: shown while it has a level to go back to.
    required property SwipeBack swipe
    // The controller's LaunchStateStore.
    required property var launchState
    // What the grid keeps free below its last row.
    readonly property real room: visible ? height + 2 * Kirigami.Units.largeSpacing : 0

    anchors.bottom: parent.bottom
    anchors.bottomMargin: Kirigami.Units.largeSpacing
    anchors.horizontalCenter: parent.horizontalCenter
    // Its implicit width is the longest word's (one word a line): as wide
    // as the text on one line, with the icon and the close button, where
    // there is room.
    width: Math.min(textWidth.advanceWidth + Kirigami.Units.iconSizes.smallMedium * 3 + Kirigami.Units.largeSpacing * 4,
                    parent.width - 2 * Kirigami.Units.largeSpacing)

    // The style draws no frame in a Plasma surface (org.kde.union knows no
    // InlineMessage there: no background, no padding): drawn here, as
    // Breeze draws an information message.
    padding: Kirigami.Units.smallSpacing
    leftPadding: Kirigami.Units.largeSpacing
    background: Rectangle {
        radius: Kirigami.Units.cornerRadius
        color: Qt.alpha(Kirigami.Theme.activeTextColor, 0.15)
        border.width: 1
        border.color: Kirigami.Theme.activeTextColor
    }

    TextMetrics {
        id: textWidth
        font: hint.font
        text: hint.text
    }

    visible: swipe.active && !!launchState && !launchState.swipeBackLearned
    type: Kirigami.MessageType.Information
    // ponytail: one icon, pointing right; a right-to-left layout gets the
    // right words but the same arrow - add a mirrored -rtl icon if asked.
    icon.name: "dev.xarbit.appgrid.swipe-back-symbolic"
    text: swipe.mirrored
        ? i18nd("dev.xarbit.appgrid", "Swipe left or press Esc to go back")
        : i18nd("dev.xarbit.appgrid", "Swipe right or press Esc to go back")
    showCloseButton: true
    onVisibleChanged: {
        // The close button only hides it: put it away for good. Not when
        // what holds it is hidden (another tab): visible follows that too.
        if (!visible && parent && parent.visible && swipe.active && launchState && !launchState.swipeBackLearned)
            launchState.learnSwipeBack()
    }

    Connections {
        target: hint.swipe
        function onBackRequested() {
            if (hint.launchState)
                hint.launchState.learnSwipeBack()
        }
    }
}
