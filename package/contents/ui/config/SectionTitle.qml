/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    The title of a group of settings, at the left, with an icon before it. A Kirigami.FormLayout
    centers the title it makes from a section's label, so this is the
    section itself: it has no label and spans both columns. In a page laid
    out by its own columns it is a heading like any other.
*/

import QtQuick
import QtQuick.Layouts

import org.kde.kirigami as Kirigami

Kirigami.Heading {
    id: title

    // A symbolic icon before the title; none, no room kept for it.
    property string iconName: ""

    readonly property real _iconRoom: iconName ? icon.width + Kirigami.Units.smallSpacing * 2 : 0
    leftPadding: LayoutMirroring.enabled ? 0 : _iconRoom
    rightPadding: LayoutMirroring.enabled ? _iconRoom : 0
    Kirigami.FormData.isSection: true
    Layout.fillWidth: true
    topPadding: Kirigami.Units.largeSpacing * 2
    level: 3
    type: Kirigami.Heading.Type.Primary
    wrapMode: Text.WordWrap
    textFormat: Text.PlainText

    // Beside the first line of the text. Decoration: the title says it.
    Kirigami.Icon {
        id: icon
        visible: title.iconName.length > 0
        anchors.left: parent.left
        y: title.topPadding + (firstLine.height - height) / 2
        width: Kirigami.Units.iconSizes.small
        height: width
        source: title.iconName
        Accessible.ignored: true
    }
    FontMetrics { id: firstLine; font: title.font }
}
