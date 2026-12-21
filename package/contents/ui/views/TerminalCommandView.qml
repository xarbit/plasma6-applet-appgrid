/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Shown while the search field holds a command for the terminal (t:): the
    command, and that Enter runs it.
*/

import QtQuick
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.plasma.components as PlasmaComponents

import "../js/constants.js" as Const

ColumnLayout {
    id: commandView

    property string argument: ""

    anchors.centerIn: parent
    spacing: Kirigami.Units.largeSpacing

    Kirigami.Icon {
        Layout.alignment: Qt.AlignHCenter
        implicitWidth: Kirigami.Units.iconSizes.huge
        implicitHeight: Kirigami.Units.iconSizes.huge
        source: "utilities-terminal"
        opacity: 0.5
    }

    PlasmaComponents.Label {
        Layout.alignment: Qt.AlignHCenter
        text: commandView.argument.trim().length === 0
            ? i18nd("dev.xarbit.appgrid", "Type a command to run in terminal")
            : i18nd("dev.xarbit.appgrid", "Press Enter to run in terminal")
        font.pointSize: Kirigami.Theme.defaultFont.pointSize * 1.1
        opacity: Const.SECONDARY_TEXT_OPACITY
    }

    PlasmaComponents.Label {
        Layout.alignment: Qt.AlignHCenter
        visible: commandView.argument.trim().length > 0
        // The command about to run, exactly as typed ("sort <a >b").
        textFormat: Text.PlainText
        text: commandView.argument.trim()
        font.family: Kirigami.Theme.fixedWidthFont.family
        font.pointSize: Kirigami.Theme.defaultFont.pointSize * 1.2
        opacity: 0.9
    }
}
