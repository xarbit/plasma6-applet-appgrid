/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    One of several choices, shown as a picture over its name: a radio button
    that looks like what it gives. Holds no state: the host binds `chosen`
    and writes in `picked`. `picture` is given the width and says its height;
    it takes no input.
*/

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts

import org.kde.kirigami as Kirigami

import "../js/radiogroup.js" as RadioGroup

QQC2.AbstractButton {
    id: choice

    property bool chosen: false
    required property Item picture
    signal picked()

    padding: Kirigami.Units.largeSpacing
    // One Tab stop for the group, its chosen one, as radio buttons.
    focusPolicy: chosen ? Qt.StrongFocus : Qt.ClickFocus
    onClicked: picked()
    // Up, down, left and right go to the neighbours, as in a group of
    // radio buttons.
    Keys.onPressed: event => {
        const all = choice.parent.children.filter(item => item instanceof QQC2.AbstractButton)
        const next = RadioGroup.neighbour(event, all, all.indexOf(choice), LayoutMirroring.enabled)
        if (next) {
            next.forceActiveFocus(Qt.TabFocusReason)
            next.click()
        }
    }

    Accessible.role: Accessible.RadioButton
    Accessible.name: text
    Accessible.checkable: true
    Accessible.checked: chosen

    contentItem: ColumnLayout {
        spacing: Kirigami.Units.smallSpacing
        Item {
            id: frame
            Layout.fillWidth: true
            implicitHeight: choice.picture.implicitHeight
            children: [choice.picture]
            Binding { choice.picture.width: frame.width }
        }
        QQC2.Label {
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.WordWrap
            text: choice.text
        }
    }
    background: Rectangle {
        radius: Kirigami.Units.cornerRadius
        color: choice.chosen ? Qt.alpha(Kirigami.Theme.highlightColor, 0.2)
             : choice.hovered ? Qt.alpha(Kirigami.Theme.highlightColor, 0.08) : "transparent"
        border.width: choice.visualFocus ? 2 : 1
        border.color: choice.visualFocus ? Kirigami.Theme.focusColor
                    : choice.chosen ? Kirigami.Theme.highlightColor : Qt.alpha(Kirigami.Theme.textColor, 0.25)
    }
}
