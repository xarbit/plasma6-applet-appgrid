/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    In an open folder, until the user has gone back by a swipe once: how to
    go back without the back button - swipe right (left in a right-to-left
    layout), or Esc (QA 2026-12-15, QA14). A swipe back out of the folder,
    or the close button, puts it away for good, in every launcher
    (LaunchStateStore.swipeBackLearned); paging between tabs does not.

    Placed over the bottom of the folder's grid; the grid keeps room below
    its last row for it (bottomMargin: the hint's room).
*/

import QtQuick
import org.kde.kirigami as Kirigami

Kirigami.InlineMessage {
    id: hint

    // The folder's PageSwipe, for its direction and its going back.
    required property PageSwipe swipe
    // A folder is open: there is a level to go back to.
    required property bool folderOpen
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

    visible: folderOpen && !!launchState && !launchState.swipeBackLearned
    type: Kirigami.MessageType.Information
    // The arrow points the way of the swipe: mirrored in a right-to-left
    // layout, as the words are (review 2026-12-27, F26-DS).
    icon.name: swipe.mirrored ? "dev.xarbit.appgrid.swipe-back-rtl-symbolic" : "dev.xarbit.appgrid.swipe-back-symbolic"
    text: swipe.mirrored
        ? i18nd("dev.xarbit.appgrid", "Swipe left or press Esc to go back")
        : i18nd("dev.xarbit.appgrid", "Swipe right or press Esc to go back")
    showCloseButton: true
    onVisibleChanged: {
        // The close button only hides it: put it away for good. Not when
        // what holds it is hidden (another tab): visible follows that too.
        if (!visible && parent && parent.visible && folderOpen && launchState && !launchState.swipeBackLearned)
            launchState.learnSwipeBack()
    }

    Connections {
        target: hint.swipe
        // Out of a folder: learned. Paging between tabs is no folder's.
        function onBackRequested() {
            if (hint.folderOpen && hint.launchState)
                hint.launchState.learnSwipeBack()
        }
    }
}
