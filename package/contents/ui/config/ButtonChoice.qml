/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    One of a few values as buttons side by side, the chosen one pressed. Only
    shows and asks: the page stores what is picked.
*/

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts

import org.kde.kirigami as Kirigami

RowLayout {
    id: choice

    // [{ value, text, icon }], the icon as one likes.
    required property var options
    required property int value
    signal picked(int value)

    spacing: Kirigami.Units.smallSpacing
    Accessible.role: Accessible.Grouping

    Repeater {
        model: choice.options
        delegate: QQC2.Button {
            id: button
            required property var modelData
            objectName: choice.objectName + modelData.value
            text: modelData.text
            icon.name: modelData.icon ?? ""
            checkable: true
            checked: choice.value === modelData.value
            Accessible.role: Accessible.RadioButton
            Accessible.checkable: true
            Accessible.checked: checked
            onClicked: {
                choice.picked(modelData.value)
                // A click toggles `checked` itself and ends its binding.
                checked = Qt.binding(() => choice.value === button.modelData.value)
            }
        }
    }
}
