/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    A check box with more to say than its name: behind a small button beside
    it, for a finger and the keyboard too - a tooltip on the box is there for
    the mouse alone.
*/

import QtQuick
import QtQuick.Controls as QQC2

import org.kde.kirigami as Kirigami

QQC2.CheckBox {
    id: box

    required property string help

    readonly property real _helpRoom: helpButton.width + Kirigami.Units.smallSpacing
    // The side the button is on: a padding does not mirror.
    leftPadding: mirrored ? _helpRoom : 0
    rightPadding: mirrored ? 0 : _helpRoom
    implicitHeight: Math.max(implicitContentHeight + topPadding + bottomPadding, implicitIndicatorHeight + topPadding + bottomPadding,
                             helpButton.implicitHeight)
    Accessible.description: help

    Kirigami.ContextualHelpButton {
        id: helpButton
        x: box.mirrored ? 0 : box.width - width
        anchors.verticalCenter: parent.verticalCenter
        toolTipText: box.help
    }
}
