/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    The launcher's dialogs: confirming a bulk launch (a selection or a
    folder's "Launch All") and a bulk hide, and renaming a favourites folder. The host decides what
    an accepted confirmation does.
*/

import QtQuick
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
        renameFolderDialog.openFor(folderId)
    }

    Kirigami.PromptDialog {
        id: bulkLaunchDialog
        objectName: "bulkLaunchDialog"
        property list<string> pendingSids: []
        property bool fromFolder: false
        title: fromFolder ? i18nd("dev.xarbit.appgrid", "Launch all in folder?")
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

    // Folder rename (#18).
    Kirigami.PromptDialog {
        id: renameFolderDialog
        objectName: "renameFolderDialog"
        property string folderId: ""
        title: i18nd("dev.xarbit.appgrid", "Rename Folder")
        standardButtons: Kirigami.Dialog.Ok | Kirigami.Dialog.Cancel

        function updateOk() {
            const ok = standardButton(Kirigami.Dialog.Ok)
            if (ok)
                ok.enabled = nameField.text.trim().length > 0
        }
        onOpened: updateOk()

        function openFor(fid) {
            folderId = fid
            nameField.text = root.favoritesGroupedModel
                ? root.favoritesGroupedModel.folderName(fid) : ""
            open()
            nameField.forceActiveFocus()
            nameField.selectAll()
        }
        onAccepted: {
            const name = nameField.text.trim()
            if (root.favoritesGroupedModel && folderId.length > 0 && name.length > 0)
                root.favoritesGroupedModel.renameFolder(folderId, name)
        }

        PlasmaComponents.TextField {
            id: nameField
            objectName: "nameField"
            // The dialog's only control: it needs a name a screen reader can
            // announce, and a hint for everyone.
            placeholderText: i18nd("dev.xarbit.appgrid", "Folder name")
            Accessible.name: i18nd("dev.xarbit.appgrid", "Folder name")
            // No name, no OK: it closed the dialog and did nothing (review
            // 2026-12-14, F26-DS).
            onTextChanged: renameFolderDialog.updateOk()
            onAccepted: {
                if (text.trim().length > 0)
                    renameFolderDialog.accept()
            }
        }
    }
}
