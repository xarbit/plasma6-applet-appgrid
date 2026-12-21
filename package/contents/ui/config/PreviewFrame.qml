/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    What a preview draws on: a piece of the launcher in its frame, drawn
    smaller where its place is narrower, or lower while the page is
    scrolled (PreviewPage). What it holds stands one below the other.
*/

import QtQuick
import QtQuick.Layouts

import org.kde.kirigami as Kirigami

Item {
    id: preview

    default property alias content: column.data
    // As wide as it is drawn where there is room.
    property real frameWidth: Kirigami.Units.gridUnit * 26
    // As tall as it gets, given the width.
    property real maximumHeight: Kirigami.Units.gridUnit * 18

    readonly property real _fit: Math.min(1, width / frame.width, height > 0 ? height / frame.height : 1)

    implicitHeight: Math.min(maximumHeight, frame.height * Math.min(1, width / frame.width))
    Accessible.role: Accessible.Graphic

    Rectangle {
        id: frame
        width: preview.frameWidth
        height: column.implicitHeight + 2 * Kirigami.Units.largeSpacing
        x: (preview.width - width * preview._fit) / 2
        scale: preview._fit
        transformOrigin: Item.TopLeft
        radius: Kirigami.Units.cornerRadius
        color: Kirigami.Theme.backgroundColor
        border.width: 1
        border.color: Qt.alpha(Kirigami.Theme.textColor, 0.25)

        ColumnLayout {
            id: column
            x: Kirigami.Units.largeSpacing
            y: Kirigami.Units.largeSpacing
            width: parent.width - 2 * Kirigami.Units.largeSpacing
            spacing: Kirigami.Units.smallSpacing
        }
    }
}
