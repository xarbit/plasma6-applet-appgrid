/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    A note under a setting: what it does, what it reaches, or - shown only
    while it is - why it is greyed out and where to change that (a
    greyed-out setting with no word looked broken). The settings pages'
    one look for it; where it shows is the caller's. A page laid out by
    its own columns rather than a FormLayout lifts the width cap
    (Layout.maximumWidth: -1).
*/

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts

import org.kde.kirigami as Kirigami

import "../js/constants.js" as Const

QQC2.Label {
    Layout.fillWidth: true
    // Its text never makes the page wider: it wraps in the room there is.
    Layout.preferredWidth: Kirigami.Units.gridUnit * 22
    Layout.maximumWidth: Kirigami.Units.gridUnit * 22
    wrapMode: Text.WordWrap
    font: Kirigami.Theme.smallFont
    opacity: Const.SECONDARY_TEXT_OPACITY
    textFormat: Text.PlainText
}
