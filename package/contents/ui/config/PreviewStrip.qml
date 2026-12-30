/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    The launcher's own strip of actions (ActionStrip) in a preview, as the
    settings make it, with as many buttons as fit in the launcher's width.
    Nothing in it can be pressed.
*/

import QtQuick

import org.kde.kirigami as Kirigami

import "../js/headeractions.js" as HeaderLogic
import "../widgets"

ActionStrip {
    id: strip
    objectName: "previewStrip"

    required property var configuration
    required property int revision
    // The launcher's own width, not this item's: they are the same but for
    // the moment of laying out.
    required property real rowWidth
    // The spacing between the search field and it.
    property real spacingBeside: 0
    // The session actions that can run (SessionControl.availability).
    required property var availability

    interactive: false
    alignment: { void revision; return configuration.actionsAlignment }
    showActionLabels: { void revision; return configuration.showActionLabels }
    hideMenuButtonLabel: { void revision; return configuration.hideMenuButtonLabel }
    headerActions: { void revision; return configuration.headerActions }
    headerActionPositions: { void revision; return configuration.headerActionPositions }
    customHeaderActions: { void revision; return configuration.customHeaderActions }
    buttonsAuto: { void revision; return configuration.headerButtonsAuto }
    buttonsMax: { void revision; return configuration.headerButtonsMax }
    menuButtonIcon: { void revision; return configuration.menuButtonIcon }
    room: ownBar ? rowWidth : HeaderLogic.room(rowWidth, spacingBeside, Kirigami.Units.gridUnit)
    updateChecker: null
    // What can run; never run from here.
    sessionActions: ({ availability: strip.availability })
}
