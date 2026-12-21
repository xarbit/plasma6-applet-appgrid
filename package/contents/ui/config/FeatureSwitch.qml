/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    One core feature (General - Enable/Disable Core Features): its switch,
    and under the switch's text what it does and what goes without it. The
    text is read with the switch by a screen reader (review 2026-12-20, UX
    N5).
*/

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts

ColumnLayout {
    id: feature

    required property var configuration
    required property int revision
    // The setting it switches.
    required property string key
    required property string text
    required property string description
    property alias switchEnabled: box.enabled

    Layout.fillWidth: true
    spacing: 0

    QQC2.CheckBox {
        id: box
        objectName: feature.key
        text: feature.text
        Accessible.description: feature.description
        checked: { void feature.revision; return feature.configuration[feature.key] }
        onToggled: feature.configuration[feature.key] = checked
    }
    SettingNote {
        objectName: feature.key + "Description"
        Layout.leftMargin: box.indicator.width + box.spacing
        Layout.maximumWidth: -1
        text: feature.description
    }
}
