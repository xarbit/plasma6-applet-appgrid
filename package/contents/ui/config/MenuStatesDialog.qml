/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    "Restore an earlier menu…" (docs/menu-editing.md): the menus saved
    before each sitting of edits, newest first, by date and time; the one
    chosen is put back - every change after it undone. The menu as it is
    now is the live one, not listed (the first one is, always); it is saved
    first, so a restore is
    undone the same way. The dialog says so, and is the confirmation itself.

    `menuTree` (MenuTreeModel) gives savedStates() and restoreState(id).
*/

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts

import org.kde.kirigami as Kirigami

Kirigami.Dialog {
    id: dialog

    property var menuTree: null

    // The states, read when it opens: newest first, the first one last.
    property var states: []
    property string chosenId: ""

    title: i18nd("dev.xarbit.appgrid", "Restore an Earlier Menu")
    preferredWidth: Kirigami.Units.gridUnit * 28
    padding: Kirigami.Units.largeSpacing
    standardButtons: Kirigami.Dialog.Cancel

    onOpened: {
        states = menuTree ? menuTree.savedStates() : []
        chosenId = ""
    }

    // When a state was saved, as the user reads a time; the first one
    // marked.
    function titleText(state) {
        const when = Qt.formatDateTime(state.when, Qt.locale().dateTimeFormat(Locale.ShortFormat))
        return state.first ? i18ndc("dev.xarbit.appgrid", "@item %1 is a date and time", "%1 – before AppGrid’s first change", when)
                           : when
    }

    customFooterActions: [
        Kirigami.Action {
            text: i18ndc("dev.xarbit.appgrid", "@action:button", "Restore")
            icon.name: "edit-undo"
            enabled: dialog.chosenId !== ""
            onTriggered: {
                if (dialog.menuTree && dialog.menuTree.restoreState(dialog.chosenId))
                    dialog.close()
            }
        }
    ]

    ColumnLayout {
        spacing: Kirigami.Units.largeSpacing

        QQC2.Label {
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            text: i18nd("dev.xarbit.appgrid", "Choose a point to go back to: every change after it is undone, in every launcher. The menu as it is now is saved first, so you can come back to it the same way.")
        }

        QQC2.Label {
            objectName: "noStates"
            Layout.fillWidth: true
            visible: dialog.states.length === 0
            wrapMode: Text.Wrap
            text: i18nd("dev.xarbit.appgrid", "No earlier menu that differs from the menu as it is now.")
        }

        QQC2.ScrollView {
            visible: dialog.states.length > 0
            Layout.fillWidth: true
            Layout.preferredHeight: Kirigami.Units.gridUnit * 16

            ListView {
                id: list
                objectName: "statesList"
                clip: true
                model: dialog.states
                delegate: QQC2.ItemDelegate {
                    required property var modelData
                    width: ListView.view.width
                    text: dialog.titleText(modelData)
                    highlighted: dialog.chosenId === modelData.id
                    onClicked: dialog.chosenId = modelData.id
                }
            }
        }
    }
}
