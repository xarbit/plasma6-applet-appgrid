/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    The launcher's dialogs: confirming a bulk launch (a selection or a
    folder's "Launch All") and a bulk hide, asking a group's name (renaming
    a favourites folder, naming or renaming a group of the menu), asking
    before a step that changes the menu, and choosing an icon. The host
    decides what an accepted one does.
*/

import QtQuick
import org.kde.iconthemes as KIconThemes
import org.kde.kirigami as Kirigami
import org.kde.plasma.components as PlasmaComponents

Item {
    id: root

    // For the folder rename (#18); null disables it.
    property var favoritesGroupedModel: null

    signal bulkLaunchAccepted(var sids)
    signal bulkHideAccepted(var sids)

    // @p fromFolder: the apps of a folder's "Launch All", not a selection.
    function confirmBulkLaunch(sids, fromFolder = false) {
        bulkLaunchDialog.pendingSids = sids
        bulkLaunchDialog.fromFolder = fromFolder
        bulkLaunchDialog.open()
    }
    function confirmBulkHide(sids) {
        bulkHideDialog.pendingSids = sids
        bulkHideDialog.open()
    }
    function renameFolder(folderId) {
        if (!favoritesGroupedModel)
            return
        askName(i18nd("dev.xarbit.appgrid", "Rename Group"), favoritesGroupedModel.folderName(folderId),
                name => favoritesGroupedModel.renameFolder(folderId, name))
    }
    // A group's name, @p current to start from: @p onName(name) on OK - there
    // is no OK without a name.
    function askName(title, current, onName) {
        renameFolderDialog.ask(title, current, onName)
    }
    // @p onAccepted() once the user says yes to @p title / @p subtitle.
    function confirm(title, subtitle, onAccepted) {
        confirmDialog.ask(title, subtitle, onAccepted)
    }
    // An icon from the theme, KDE's chooser: @p onIcon(name) when one is picked.
    function chooseIcon(onIcon) {
        iconDialog.onIcon = onIcon
        iconDialog.open()
    }

    Kirigami.PromptDialog {
        id: bulkLaunchDialog
        objectName: "bulkLaunchDialog"
        property list<string> pendingSids: []
        property bool fromFolder: false
        title: fromFolder ? i18nd("dev.xarbit.appgrid", "Launch all in group?")
                          : i18nd("dev.xarbit.appgrid", "Launch all selected?")
        subtitle: i18ndp("dev.xarbit.appgrid",
            "Open %1 application at once?",
            "Open %1 applications at once?",
            pendingSids.length)
        standardButtons: Kirigami.Dialog.Ok | Kirigami.Dialog.Cancel
        onAccepted: root.bulkLaunchAccepted(pendingSids)
    }

    Kirigami.PromptDialog {
        id: bulkHideDialog
        objectName: "bulkHideDialog"
        property list<string> pendingSids: []
        title: i18nd("dev.xarbit.appgrid", "Hide selected applications?")
        subtitle: i18ndp("dev.xarbit.appgrid",
            "Hide %1 application from AppGrid? You can unhide it later in Settings → Hidden Applications.",
            "Hide %1 applications from AppGrid? You can unhide them later in Settings → Hidden Applications.",
            pendingSids.length)
        standardButtons: Kirigami.Dialog.Ok | Kirigami.Dialog.Cancel
        onAccepted: root.bulkHideAccepted(pendingSids)
    }

    // A group's name: a favourites folder's rename (#18), a menu group's
    // name or rename (docs/menu-editing.md).
    Kirigami.PromptDialog {
        id: renameFolderDialog
        objectName: "renameFolderDialog"
        property var onName: null
        title: i18nd("dev.xarbit.appgrid", "Rename Group")
        standardButtons: Kirigami.Dialog.Ok | Kirigami.Dialog.Cancel

        function updateOk() {
            const ok = standardButton(Kirigami.Dialog.Ok)
            if (ok)
                ok.enabled = nameField.text.trim().length > 0
        }
        onOpened: updateOk()

        function ask(heading, current, callback) {
            title = heading
            onName = callback
            nameField.text = current
            open()
            nameField.forceActiveFocus()
            nameField.selectAll()
        }
        onAccepted: {
            const name = nameField.text.trim()
            if (onName && name.length > 0)
                onName(name)
        }

        PlasmaComponents.TextField {
            id: nameField
            objectName: "nameField"
            // The dialog's only control: it needs a name a screen reader can
            // announce, and a hint for everyone.
            placeholderText: i18nd("dev.xarbit.appgrid", "Group name")
            Accessible.name: i18nd("dev.xarbit.appgrid", "Group name")
            // No name, no OK: it closed the dialog and did nothing (review
            // 2026-12-14, F26-DS).
            onTextChanged: renameFolderDialog.updateOk()
            onAccepted: {
                if (text.trim().length > 0)
                    renameFolderDialog.accept()
            }
        }
    }

    // Before a step that changes the menu for every launcher (a group
    // deleted, restored to the system's).
    Kirigami.PromptDialog {
        id: confirmDialog
        objectName: "confirmDialog"
        property var onYes: null
        function ask(heading, text, callback) {
            title = heading
            subtitle = text
            onYes = callback
            open()
        }
        standardButtons: Kirigami.Dialog.Ok | Kirigami.Dialog.Cancel
        onAccepted: {
            if (onYes)
                onYes()
        }
    }

    // KDE's icon chooser, as the settings' icon buttons use it.
    KIconThemes.IconDialog {
        id: iconDialog
        objectName: "iconDialog"
        property var onIcon: null
        onIconNameChanged: name => {
            if (onIcon && name)
                onIcon(name)
        }
    }
}
