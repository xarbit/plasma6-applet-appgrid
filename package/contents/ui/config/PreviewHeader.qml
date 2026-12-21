/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    The launcher's header in a preview, as the settings make it: the search
    field and the launcher's own strip of buttons (HeaderActionStrip), as
    many as fit in the width it is given. Nothing in it can be pressed.
*/

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts

import org.kde.kirigami as Kirigami

import "../js/headeractions.js" as HeaderLogic
import "../js/scale.js" as Scale
import "../widgets"

RowLayout {
    id: header

    required property var configuration
    required property int revision
    // The launcher's own width, not this item's: they are the same but for
    // the moment of laying out.
    required property real rowWidth
    // The session actions that can run (SessionControl.availability).
    required property var availability
    property alias strip: strip

    readonly property real _textScale: { void revision; return Scale.textScale(configuration.iconSize, configuration.independentTextSize) }

    spacing: Kirigami.Units.largeSpacing

    QQC2.TextField {
        objectName: "previewField"
        Layout.fillWidth: true
        Layout.minimumWidth: 0
        readOnly: true
        focusPolicy: Qt.NoFocus
        hoverEnabled: false
        Accessible.ignored: true
        placeholderText: {
            void header.revision
            return header.configuration.searchPlaceholder || (header.configuration.enableSearchCommands
                ? i18nd("dev.xarbit.appgrid", "Search apps or type ? for commands") : i18nd("dev.xarbit.appgrid", "Search apps"))
        }
        font.pointSize: Kirigami.Theme.defaultFont.pointSize * 1.3 * header._textScale
    }
    HeaderActionStrip {
        id: strip
        objectName: "previewStrip"
        interactive: false
        showActionLabels: { void header.revision; return header.configuration.showActionLabels }
        hideMenuButtonLabel: { void header.revision; return header.configuration.hideMenuButtonLabel }
        headerActions: { void header.revision; return header.configuration.headerActions }
        customHeaderActions: { void header.revision; return header.configuration.customHeaderActions }
        buttonsAuto: { void header.revision; return header.configuration.headerButtonsAuto }
        buttonsMax: { void header.revision; return header.configuration.headerButtonsMax }
        menuButtonIcon: { void header.revision; return header.configuration.menuButtonIcon }
        room: HeaderLogic.room(header.rowWidth, header.spacing, Kirigami.Units.gridUnit * 10)
        updateChecker: null
        // What can run; never run from here.
        sessionActions: ({ availability: header.availability })
    }
}
