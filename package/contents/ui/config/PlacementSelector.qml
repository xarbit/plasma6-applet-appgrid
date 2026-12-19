/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Segmented Bar / Menu / Off placement selector, shared by the built-in
    header-action editor (HeaderActionsConfig) and the custom-action editor
    (CustomHeaderActionsEditor) so the placement vocabulary lives in one place.
*/

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import QtQuick.Controls as QQC2
import "../js/headeractions.js" as HeaderActions

RowLayout {
    id: root

    // The currently-selected placement ("bar" | "menu" | "off").
    property string current
    // What is placed (the action's name), for assistive tech: each button
    // said only "Bar", "Menu" or "Off", for every row (review 2026-12-14
    // second round, F14-DS).
    property string subject
    signal placementChosen(string placement)

    spacing: 0

    readonly property var _order: HeaderActions.PLACEMENTS
    readonly property var _label: ({
        "bar": i18nd("dev.xarbit.appgrid", "Bar"),
        "menu": i18nd("dev.xarbit.appgrid", "Menu"),
        "off": i18nd("dev.xarbit.appgrid", "Off")
    })

    Repeater {
        model: root._order
        delegate: QQC2.Button {
            required property string modelData
            id: placementButton
            text: root._label[modelData]
            // Each a button, the chosen one checked: flat ones read as plain
            // text, not as choices.
            checkable: true
            checked: root.current === modelData
            // One of three, shown only by look: say so to assistive tech.
            Accessible.role: Accessible.RadioButton
            Accessible.name: root.subject.length > 0
                ? i18ndc("dev.xarbit.appgrid", "@action:button %1 is a header action's name, %2 where it is placed (Bar, Menu or Off)", "%1: %2", root.subject, text)
                : text
            Accessible.checkable: true
            Accessible.checked: root.current === modelData
            onClicked: {
                root.placementChosen(modelData)
                // A click toggles `checked` itself and ends its binding.
                placementButton.checked = Qt.binding(() => root.current === placementButton.modelData)
            }
        }
    }
}
