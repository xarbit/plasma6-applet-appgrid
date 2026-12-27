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
import QtQuick.Controls as QQC2
import QtQuick.Layouts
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
    // @p actionText / @p actionIcon: the button that does it - named for
    // the act, not "OK" (KDE's HIG; review 2026-12-20, U4).
    function confirm(title, subtitle, onAccepted, actionText, actionIcon) {
        confirmDialog.ask(title, subtitle, onAccepted, actionText, actionIcon)
    }
    // A group's name and icon in one, headed @p title ("Edit Category", "New
    // Category"): @p iconsOf(context) the theme's icon names of a
    // KIconLoader::Context to choose from, @p onDone(name, icon) on OK - no
    // OK without a name. Inside the launcher: KDE's own icon chooser is a
    // window of its own and shows behind the launcher's overlay.
    // @p note: said under the name, where a rename has more to it.
    function editGroup(title, name, icon, iconsOf, onDone, note) {
        editGroupDialog.ask(title, name, icon, iconsOf, onDone, note)
    }
    // None of them open: the launcher closed (or opens) with one, and it was
    // still there the next time - the icon chooser over the grid (owner,
    // 2026-12-23). Closed as Cancel is: nothing of it done.
    function closeAll() {
        for (const dialog of [bulkLaunchDialog, bulkHideDialog, renameFolderDialog, confirmDialog, editGroupDialog])
            dialog.close()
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
        property string actionText: ""
        property string actionIcon: ""
        function ask(heading, text, callback, doText, doIcon) {
            title = heading
            subtitle = text
            onYes = callback
            actionText = doText || ""
            actionIcon = doIcon || ""
            open()
        }
        standardButtons: Kirigami.Dialog.Cancel
        customFooterActions: [
            Kirigami.Action {
                text: confirmDialog.actionText || i18ndc("dev.xarbit.appgrid", "@action:button", "OK")
                icon.name: confirmDialog.actionIcon || "dialog-ok"
                onTriggered: confirmDialog.accept()
            }
        ]
        onAccepted: {
            if (onYes)
                onYes()
        }
    }

    // A group's name and icon, inside the launcher - as KDE's icon chooser:
    // the theme's icons by kind, searched by name, symbolic ones or not.
    Kirigami.Dialog {
        id: editGroupDialog
        objectName: "editGroupDialog"
        property var onDone: null
        property var iconsOf: null
        property var allIcons: []
        property string chosenIcon: ""
        property string note: ""
        // 0 all, 1 only symbolic, 2 no symbolic.
        property int symbolic: 0
        // The icons whose name holds what is typed, case aside.
        readonly property var shownIcons: {
            const query = iconSearch.text.trim().toLowerCase()
            return allIcons.filter(name => {
                const isSymbolic = name.endsWith("-symbolic")
                if ((symbolic === 1 && !isSymbolic) || (symbolic === 2 && isSymbolic))
                    return false
                return query.length === 0 || name.toLowerCase().indexOf(query) >= 0
            })
        }
        standardButtons: Kirigami.Dialog.Ok | Kirigami.Dialog.Cancel
        preferredWidth: Kirigami.Units.gridUnit * 30
        padding: Kirigami.Units.largeSpacing

        function updateOk() {
            const ok = standardButton(Kirigami.Dialog.Ok)
            if (ok)
                ok.enabled = editName.text.trim().length > 0
        }
        function loadIcons() {
            allIcons = iconsOf ? iconsOf(iconContext.currentValue) || [] : []
        }
        // The chosen icon current and in view, where it is shown (U10).
        function showChosen() {
            iconGrid.currentIndex = shownIcons.indexOf(chosenIcon)
            if (iconGrid.currentIndex >= 0)
                iconGrid.positionViewAtIndex(iconGrid.currentIndex, GridView.Contain)
        }
        onShownIconsChanged: showChosen()
        onOpened: updateOk()
        function ask(heading, name, icon, icons, callback, aside) {
            title = heading
            onDone = callback
            note = aside || ""
            iconsOf = icons
            chosenIcon = icon || ""
            symbolic = 0
            editName.text = name
            iconSearch.text = ""
            iconContext.currentIndex = 0
            loadIcons()
            open()
            showChosen()
            editName.forceActiveFocus()
            editName.selectAll()
        }
        // Enter, in the field or on an icon: a group has a name.
        function acceptNamed() {
            if (editName.text.trim().length > 0)
                accept()
        }
        onAccepted: {
            const name = editName.text.trim()
            if (onDone && name.length > 0)
                onDone(name, chosenIcon)
        }

        ColumnLayout {
            spacing: Kirigami.Units.largeSpacing

            RowLayout {
                Layout.fillWidth: true
                spacing: Kirigami.Units.largeSpacing
                Kirigami.Icon {
                    objectName: "chosenIcon"
                    Layout.preferredWidth: Kirigami.Units.iconSizes.large
                    Layout.preferredHeight: Kirigami.Units.iconSizes.large
                    source: editGroupDialog.chosenIcon || "folder"
                    Accessible.ignored: true
                }
                PlasmaComponents.TextField {
                    id: editName
                    objectName: "editNameField"
                    Layout.fillWidth: true
                    placeholderText: i18nd("dev.xarbit.appgrid", "Name")
                    Accessible.name: i18nd("dev.xarbit.appgrid", "Name")
                    onTextChanged: editGroupDialog.updateOk()
                    onAccepted: editGroupDialog.acceptNamed()
                }
            }
            PlasmaComponents.Label {
                objectName: "editGroupNote"
                Layout.fillWidth: true
                visible: editGroupDialog.note !== ""
                text: editGroupDialog.note
                wrapMode: Text.Wrap
                font: Kirigami.Theme.smallFont
                opacity: 0.8
            }
            RowLayout {
                Layout.fillWidth: true
                // KIconLoader::Context's values.
                // Qt Quick Controls', not Plasma's: Plasma's combo box sizes
                // itself by its text field and looped on width and height in
                // this row.
                QQC2.ComboBox {
                    id: iconContext
                    objectName: "iconContext"
                    Layout.preferredWidth: Kirigami.Units.gridUnit * 8
                    textRole: "text"
                    valueRole: "value"
                    Accessible.name: i18nd("dev.xarbit.appgrid", "Kind of icons")
                    model: [
                        { value: 0, text: i18ndc("dev.xarbit.appgrid", "@item:inlistbox icons of every kind", "All") },
                        { value: 1, text: i18ndc("dev.xarbit.appgrid", "@item:inlistbox icon kind", "Actions") },
                        { value: 2, text: i18ndc("dev.xarbit.appgrid", "@item:inlistbox icon kind", "Applications") },
                        { value: 6, text: i18ndc("dev.xarbit.appgrid", "@item:inlistbox icon kind", "Categories") },
                        { value: 3, text: i18ndc("dev.xarbit.appgrid", "@item:inlistbox icon kind", "Devices") },
                        { value: 7, text: i18ndc("dev.xarbit.appgrid", "@item:inlistbox icon kind", "Emblems") },
                        { value: 8, text: i18ndc("dev.xarbit.appgrid", "@item:inlistbox icon kind", "Emotes") },
                        { value: 4, text: i18ndc("dev.xarbit.appgrid", "@item:inlistbox icon kind", "File Types") },
                        { value: 10, text: i18ndc("dev.xarbit.appgrid", "@item:inlistbox icon kind", "Places") },
                        { value: 11, text: i18ndc("dev.xarbit.appgrid", "@item:inlistbox icon kind", "Status") }
                    ]
                    onActivated: editGroupDialog.loadIcons()
                }
                PlasmaComponents.TextField {
                    id: iconSearch
                    objectName: "iconSearchField"
                    Layout.fillWidth: true
                    placeholderText: i18nd("dev.xarbit.appgrid", "Search icons…")
                    Accessible.name: i18nd("dev.xarbit.appgrid", "Search icons")
                }
                PlasmaComponents.ToolButton {
                    id: symbolicButton
                    objectName: "symbolicFilter"
                    icon.name: "view-filter"
                    display: PlasmaComponents.AbstractButton.IconOnly
                    text: i18nd("dev.xarbit.appgrid", "Symbolic icons")
                    checked: editGroupDialog.symbolic !== 0
                    onClicked: symbolicMenu.popup(symbolicButton, 0, symbolicButton.height)
                    PlasmaComponents.ToolTip.text: text
                    PlasmaComponents.ToolTip.visible: hovered
                    PlasmaComponents.ToolTip.delay: Kirigami.Units.toolTipDelay
                    PlasmaComponents.Menu {
                        id: symbolicMenu
                        Repeater {
                            model: [i18ndc("dev.xarbit.appgrid", "@item:inmenu symbolic icons", "All"),
                                    i18nd("dev.xarbit.appgrid", "Only Symbolic"),
                                    i18nd("dev.xarbit.appgrid", "No Symbolic")]
                            delegate: PlasmaComponents.MenuItem {
                                required property int index
                                required property string modelData
                                text: modelData
                                checkable: true
                                autoExclusive: true
                                checked: editGroupDialog.symbolic === index
                                onTriggered: editGroupDialog.symbolic = index
                            }
                        }
                    }
                }
            }
            // The scroll bar beside the icons, not over the last column.
            PlasmaComponents.ScrollView {
                Layout.fillWidth: true
                Layout.preferredHeight: Kirigami.Units.gridUnit * 18
                GridView {
                    id: iconGrid
                    objectName: "iconGrid"
                    readonly property real minCell: Kirigami.Units.gridUnit * 5
                    clip: true
                    // Whole cells across the width, no gap at the right.
                    cellWidth: width / Math.max(1, Math.floor(width / minCell))
                    cellHeight: Kirigami.Units.iconSizes.large + Kirigami.Units.gridUnit * 2.5
                    model: editGroupDialog.shownIcons
                    // One tab stop, the arrows choose (U10); the cells take
                    // no focus of their own.
                    activeFocusOnTab: true
                    keyNavigationEnabled: true
                    onCurrentIndexChanged: {
                        if (activeFocus && currentIndex >= 0)
                            editGroupDialog.chosenIcon = editGroupDialog.shownIcons[currentIndex]
                    }
                    Keys.onReturnPressed: editGroupDialog.acceptNamed()
                    Keys.onEnterPressed: editGroupDialog.acceptNamed()
                    Accessible.role: Accessible.List
                    Accessible.name: i18nd("dev.xarbit.appgrid", "Icons")
                    delegate: PlasmaComponents.ItemDelegate {
                        id: iconCell
                        required property int index
                        required property string modelData
                        width: iconGrid.cellWidth
                        height: iconGrid.cellHeight
                        focusPolicy: Qt.NoFocus
                        highlighted: modelData === editGroupDialog.chosenIcon
                        Accessible.role: Accessible.ListItem
                        Accessible.name: modelData
                        Accessible.selected: highlighted
                        onClicked: {
                            editGroupDialog.chosenIcon = modelData
                            iconGrid.currentIndex = index
                        }
                        contentItem: ColumnLayout {
                            spacing: Kirigami.Units.smallSpacing
                            Kirigami.Icon {
                                Layout.alignment: Qt.AlignHCenter
                                Layout.preferredWidth: Kirigami.Units.iconSizes.large
                                Layout.preferredHeight: Kirigami.Units.iconSizes.large
                                source: iconCell.modelData
                            }
                            PlasmaComponents.Label {
                                Layout.fillWidth: true
                                Layout.fillHeight: true
                                text: iconCell.modelData
                                horizontalAlignment: Text.AlignHCenter
                                verticalAlignment: Text.AlignTop
                                wrapMode: Text.Wrap
                                maximumLineCount: 2
                                elide: Text.ElideRight
                                font: Kirigami.Theme.smallFont
                            }
                        }
                    }
                }
            }
        }
    }
}
