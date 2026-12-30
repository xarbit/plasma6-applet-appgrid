/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    A simple centered empty-state: a large dimmed icon over a wrapped label.
    Not PlasmaExtras.PlaceholderMessage: its heading and explanation render
    AutoText and do not let a caller change that, and "No results for ..."
    carries what the user typed - markup there (an <img> with a URL) would
    render and fetch. This label is plain text. Set iconSource + text (or
    no text, for the icon alone); size/position it from the caller.
*/

import QtQuick
import QtQuick.Layouts
import org.kde.plasma.components as PlasmaComponents

import org.kde.kirigami as Kirigami

import "../js/constants.js" as Const

ColumnLayout {
    property alias iconSource: icon.source
    property alias text: label.text

    spacing: Kirigami.Units.largeSpacing

    Kirigami.Icon {
        id: icon
        Layout.alignment: Qt.AlignHCenter
        implicitWidth: Kirigami.Units.iconSizes.huge
        implicitHeight: Kirigami.Units.iconSizes.huge
        opacity: 0.6
    }
    PlasmaComponents.Label {
        id: label
        Layout.fillWidth: true
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.WordWrap
        // Callers pass what the user typed or a runner pasted: never markup.
        textFormat: Text.PlainText
        visible: text.length > 0
        opacity: Const.SECONDARY_TEXT_OPACITY
    }
}
