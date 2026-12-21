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

import "../js/radiogroup.js" as RadioGroup

RowLayout {
    id: choice

    // Its question is the user's Accessible.name: the form's label is not read.
    // [{ value, text, icon }], the icon as one likes.
    required property var options
    required property int value
    signal picked(int value)

    spacing: Kirigami.Units.smallSpacing
    Accessible.role: Accessible.Grouping

    Repeater {
        id: buttons
        model: choice.options
        delegate: QQC2.Button {
            id: button
            required property var modelData
            required property int index
            objectName: choice.objectName + modelData.value
            text: modelData.text
            icon.name: modelData.icon ?? ""
            checkable: true
            // One Tab stop for the group, its chosen one, as radio buttons.
            focusPolicy: checked ? Qt.StrongFocus : Qt.ClickFocus
            checked: choice.value === modelData.value
            Accessible.role: Accessible.RadioButton
            Accessible.checkable: true
            Accessible.checked: checked
            Keys.onPressed: event => {
                const all = choice.options.map((option, i) => buttons.itemAt(i))
                const next = RadioGroup.neighbour(event, all, index, LayoutMirroring.enabled)
                if (next) {
                    next.forceActiveFocus(Qt.TabFocusReason)
                    next.click()
                }
            }
            onClicked: {
                choice.picked(modelData.value)
                // A click toggles `checked` itself and ends its binding.
                checked = Qt.binding(() => choice.value === button.modelData.value)
            }
        }
    }
}
