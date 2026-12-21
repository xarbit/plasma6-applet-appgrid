/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    The launcher's search bar in a preview, as the settings make it: the
    search field, and the actions where they stand beside it. Nothing in it
    can be pressed.
*/

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts

import org.kde.kirigami as Kirigami

import "../js/scale.js" as Scale

RowLayout {
    id: searchBar

    required property var configuration
    required property int revision
    // The launcher's own width, not this item's: they are the same but for
    // the moment of laying out.
    required property real rowWidth
    // The session actions that can run (SessionControl.availability).
    required property var availability
    // The actions stand in it.
    property bool actionsShown: true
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
            void searchBar.revision
            return searchBar.configuration.searchPlaceholder || (searchBar.configuration.enableSearchCommands
                ? i18nd("dev.xarbit.appgrid", "Search apps or type ? for commands") : i18nd("dev.xarbit.appgrid", "Search apps"))
        }
        font.pointSize: Kirigami.Theme.defaultFont.pointSize * 1.3 * searchBar._textScale
    }
    PreviewStrip {
        id: strip
        visible: searchBar.actionsShown
        configuration: searchBar.configuration
        revision: searchBar.revision
        rowWidth: searchBar.rowWidth
        spacingBeside: searchBar.spacing
        availability: searchBar.availability
    }
}
