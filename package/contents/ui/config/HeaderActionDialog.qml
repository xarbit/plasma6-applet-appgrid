/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    A header action of the user's own (#196), new or changed: its icon, name
    and command. OK gives the record to edit()'s @p onDone; one without a
    command is none, so OK waits for it.
*/

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts

import org.kde.kirigami as Kirigami

import "../js/customheaderactions.js" as CustomHeaderActions

Kirigami.Dialog {
    id: dialog

    property var _record: ({})
    property var _onDone: null

    // @p record: as customheaderactions.js has them; its id and what the
    // dialog does not show are kept.
    function edit(record, isNew, onDone) {
        _record = record
        _onDone = onDone
        title = isNew ? i18ndc("dev.xarbit.appgrid", "@title:window", "Add Action") : i18ndc("dev.xarbit.appgrid", "@title:window", "Edit Action")
        icon.iconName = record.icon
        name.text = record.label
        command.text = record.command
        terminal.checked = record.runInTerminal
        open()
    }

    preferredWidth: Kirigami.Units.gridUnit * 26
    padding: Kirigami.Units.largeSpacing
    standardButtons: Kirigami.Dialog.Ok | Kirigami.Dialog.Cancel
    onOpened: {
        _updateOk()
        name.forceActiveFocus(Qt.TabFocusReason)
    }
    onAccepted: _onDone(Object.assign({}, _record, {
        icon: icon.iconName || CustomHeaderActions.DEFAULT_ICON, label: name.text.trim(),
        command: command.text.trim(), runInTerminal: terminal.checked }))

    function _updateOk() {
        const ok = standardButton(Kirigami.Dialog.Ok)
        if (ok)
            ok.enabled = command.text.trim().length > 0
    }
    function _acceptWithCommand() {
        if (command.text.trim().length > 0)
            accept()
    }

    Kirigami.FormLayout {
        IconNamePicker {
            id: icon
            Kirigami.FormData.label: i18ndc("dev.xarbit.appgrid", "@label:chooser", "Icon:")
            fallbackIcon: CustomHeaderActions.DEFAULT_ICON
            onPicked: name => iconName = name
        }
        QQC2.TextField {
            id: name
            objectName: "actionName"
            Kirigami.FormData.label: i18ndc("dev.xarbit.appgrid", "@label:textbox", "Name:")
            Layout.fillWidth: true
            onAccepted: dialog._acceptWithCommand()
        }
        QQC2.TextField {
            id: command
            objectName: "actionCommand"
            Kirigami.FormData.label: i18ndc("dev.xarbit.appgrid", "@label:textbox", "Command:")
            Layout.fillWidth: true
            placeholderText: "systemctl --user restart plasma-plasmashell"
            onTextChanged: dialog._updateOk()
            onAccepted: dialog._acceptWithCommand()
        }
        QQC2.CheckBox {
            id: terminal
            objectName: "actionTerminal"
            text: i18ndc("dev.xarbit.appgrid", "@option:check", "Run in a terminal")
        }
    }
}
