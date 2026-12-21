/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    A settings page's column: in the middle, no wider than reads well. The
    host scrolls it (a page with a preview is a PreviewPage instead).
*/

import QtQuick
import QtQuick.Layouts

import org.kde.kirigami as Kirigami

Item {
    default property alias content: column.data

    implicitHeight: column.implicitHeight

    ColumnLayout {
        id: column
        anchors.horizontalCenter: parent.horizontalCenter
        width: Math.min(parent.width, Kirigami.Units.gridUnit * 36)
        spacing: Kirigami.Units.largeSpacing
    }
}
