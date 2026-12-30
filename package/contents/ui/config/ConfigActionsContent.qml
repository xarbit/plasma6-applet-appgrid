/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Plasmoid-free body of the Actions settings page: a preview of the bar
    they stand in, how many have a button, and the actions in their order.
    Where the bar stands is the Appearance page's (Placement). Hosts inject `configuration` (read/write)
    and give it their page: it scrolls itself (PreviewPage). Value bindings depend on
    `revision` so a host can force a re-read after revert / load-defaults.
*/

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts

import org.kde.kirigami as Kirigami
import dev.xarbit.appgrid.models

import "../js/constants.js" as Const
import "../js/customheaderactions.js" as CustomHeaderActions
import "../js/headeractions.js" as HeaderActions

PreviewPage {
    id: root

    // -- Injected context --------------------------------------------------
    property var configuration
    property bool isUniversalBuild: true
    // Each setting's {min, max} (SharedSettings::ranges).
    required property var ranges
    // A Panel widget opened the settings: its popup starts at a width of
    // its own, whatever the icons per row.
    property bool popup: false
    property int revision: 0

    // Which session actions the system can run right now, so the list can
    // grey out the rest (#194).
    SessionControl { id: session }

    readonly property var stored: {
        void root.revision
        const c = root.configuration
        return HeaderActions.state({ headerActions: c.headerActions, positions: c.headerActionPositions, customs: CustomHeaderActions.parse(c.customHeaderActions),
                                     auto: c.headerButtonsAuto, max: c.headerButtonsMax, universalBuild: root.isUniversalBuild,
                                     available: Object.assign({ settings: true, pin: true }, session.availability) })
    }
    // All of it at once, whatever changed: a 1.9 list says places, not a
    // number, until it is saved anew.
    function _save(rows, auto, max) {
        const out = HeaderActions.serialize(rows, root.stored.absent)
        root.configuration.headerButtonsAuto = auto
        root.configuration.headerButtonsMax = max
        root.configuration.customHeaderActions = out.customHeaderActions
        root.configuration.headerActionPositions = out.headerActionPositions
        root.configuration.headerActions = out.headerActions
    }

    readonly property bool shown: { void root.revision; return root.configuration.showActions }
    readonly property bool beside: { void root.revision; return root.configuration.actionsBesideSearch }

    compactHeight: actionsPreview.compactHeight
    preview: ActionsPreview {
        id: actionsPreview
        anchors.fill: parent
        configuration: root.configuration
        revision: root.revision
        columns: { void root.revision; return root.popup ? Const.POPUP_COLUMNS : root.configuration.gridColumns }
        availability: session.availability
        beside: root.beside
        shown: root.shown
    }

    SettingNote {
        Layout.maximumWidth: -1
        horizontalAlignment: Text.AlignHCenter
        text: i18ndcp("dev.xarbit.appgrid", "@info the launcher's width", "At %1 icon per row", "At %1 icons per row", actionsPreview.columns)
    }

    Kirigami.InlineMessage {
        objectName: "actionsOffNote"
        Layout.fillWidth: true
        visible: !root.shown
        text: i18nd("dev.xarbit.appgrid", "The launcher shows no actions. Switch them on under Appearance → Placement.")
    }

    // No title: what the preview shows, right under it.
    Kirigami.FormLayout {
        Layout.fillWidth: true
        enabled: root.shown

        RowLayout {
            Kirigami.FormData.label: i18nd("dev.xarbit.appgrid", "Buttons:")
            spacing: Kirigami.Units.largeSpacing
            QQC2.CheckBox {
                objectName: "headerButtonsAuto"
                text: i18ndc("dev.xarbit.appgrid", "@option:check how many actions have a button", "As many as fit")
                checked: root.stored.auto
                // Switched off, it starts at what shows now.
                onToggled: root._save(root.stored.rows, checked, checked ? root.stored.max : Math.min(actionsPreview.count, root.ranges.headerButtonsMax.max))
            }
            QQC2.SpinBox {
                objectName: "headerButtonsMax"
                enabled: !root.stored.auto
                from: root.ranges.headerButtonsMax.min
                to: root.ranges.headerButtonsMax.max
                value: root.stored.auto ? actionsPreview.count : root.stored.max
                onValueModified: root._save(root.stored.rows, false, value)
                Accessible.name: i18nd("dev.xarbit.appgrid", "Buttons, at most")
            }
            QQC2.Label {
                enabled: !root.stored.auto
                text: i18ndc("dev.xarbit.appgrid", "@label after a number of buttons", "at most")
            }
        }
        SettingNote {
            objectName: "buttonsNote"
            text: !root.beside ? i18nd("dev.xarbit.appgrid", "As many as the bar has room for, more in a wider launcher; the rest are under “More”.")
                : root.stored.auto
                ? i18nd("dev.xarbit.appgrid", "The search field keeps its room. A wider launcher shows more buttons; the rest are under “More”.")
                : i18nd("dev.xarbit.appgrid", "Many buttons squeeze the search field. The rest are under “More”.")
        }
        // Beside the search field they have no room to choose from.
        ButtonChoice {
            objectName: "actionsAlignment"
            visible: !root.beside
            Kirigami.FormData.label: i18nd("dev.xarbit.appgrid", "Alignment:")
            Accessible.name: i18nd("dev.xarbit.appgrid", "Alignment")
            options: [{ value: Const.Alignment.Left, icon: "align-horizontal-left", text: i18ndc("dev.xarbit.appgrid", "@option:radio where the buttons stand", "Left") },
                      { value: Const.Alignment.Center, icon: "align-horizontal-center", text: i18ndc("dev.xarbit.appgrid", "@option:radio where the buttons stand", "Center") },
                      { value: Const.Alignment.Right, icon: "align-horizontal-right", text: i18ndc("dev.xarbit.appgrid", "@option:radio where the buttons stand", "Right") }]
            value: { void root.revision; return root.configuration.actionsAlignment }
            onPicked: value => root.configuration.actionsAlignment = value
        }
        QQC2.CheckBox {
            id: showActionLabels
            objectName: "showActionLabels"
            Kirigami.FormData.label: i18nd("dev.xarbit.appgrid", "Labels:")
            text: i18nd("dev.xarbit.appgrid", "Show labels")
            checked: { void root.revision; return root.configuration.showActionLabels }
            onToggled: root.configuration.showActionLabels = checked
        }
        QQC2.CheckBox {
            Layout.leftMargin: Kirigami.Units.gridUnit
            enabled: showActionLabels.checked
            text: i18nd("dev.xarbit.appgrid", "Except on “More”")
            checked: { void root.revision; return root.configuration.hideMenuButtonLabel }
            onToggled: root.configuration.hideMenuButtonLabel = checked
        }
        // Custom icon for the overflow (⋮) menu button (#190).
        RowLayout {
            Kirigami.FormData.label: i18nd("dev.xarbit.appgrid", "“More” button icon:")
            spacing: Kirigami.Units.smallSpacing
            IconNamePicker {
                iconName: { void root.revision; return root.configuration.menuButtonIcon }
                fallbackIcon: HeaderActions.MENU_BUTTON_DEFAULT_ICON
                onPicked: name => root.configuration.menuButtonIcon = name
            }
            QQC2.ToolButton {
                visible: { void root.revision; return root.configuration.menuButtonIcon.length > 0 }
                icon.name: "edit-clear"
                display: QQC2.AbstractButton.IconOnly
                onClicked: root.configuration.menuButtonIcon = ""
                QQC2.ToolTip.text: i18nd("dev.xarbit.appgrid", "Reset to default")
                Accessible.name: QQC2.ToolTip.text
                QQC2.ToolTip.visible: hovered
                QQC2.ToolTip.delay: Kirigami.Units.toolTipDelay
            }
        }
    }

    ActionsList {
        objectName: "launcherActions"
        enabled: root.shown
        Layout.fillWidth: true
        Layout.topMargin: Kirigami.Units.largeSpacing
        rows: root.stored.rows
        // Each its own place in a bar of their own; beside the search field
        // they stand together.
        positions: !root.beside
        availability: session.availability
        lastWithButton: actionsPreview.lastWithButton
        onEdited: rows => root._save(rows, root.stored.auto, root.stored.max)
    }
}
