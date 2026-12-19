/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Why a setting is greyed out, and where to change that - shown under it
    only while it is. A greyed-out setting with no word looked broken.
*/

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts

import org.kde.kirigami as Kirigami

QQC2.Label {
    Layout.fillWidth: true
    Layout.maximumWidth: Kirigami.Units.gridUnit * 22
    wrapMode: Text.WordWrap
    font: Kirigami.Theme.smallFont
    opacity: 0.7
    textFormat: Text.PlainText
}
