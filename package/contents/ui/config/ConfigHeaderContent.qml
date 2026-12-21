/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Plasmoid-free body of the Header settings page: a preview of the
    header, the search field's text, how many buttons stand beside it, and
    the actions in their order. Hosts inject `configuration` (read/write) and place this
    Item inside their own page (giving it a width). Value bindings depend on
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

Item {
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

    implicitHeight: column.implicitHeight

    // Which session actions the system can run right now, so the list can
    // grey out the rest (#194).
    SessionControl { id: session }

    readonly property var stored: {
        void root.revision
        const c = root.configuration
        return HeaderActions.state({ headerActions: c.headerActions, customs: CustomHeaderActions.parse(c.customHeaderActions),
                                     auto: c.headerButtonsAuto, max: c.headerButtonsMax, universalBuild: root.isUniversalBuild,
                                     available: Object.assign({ settings: true }, session.availability) })
    }
    // All of it at once, whatever changed: a 1.9 list says places, not a
    // number, until it is saved anew.
    function _save(rows, auto, max) {
        const out = HeaderActions.serialize(rows)
        root.configuration.headerButtonsAuto = auto
        root.configuration.headerButtonsMax = max
        root.configuration.customHeaderActions = out.customHeaderActions
        root.configuration.headerActions = out.headerActions
    }

    ColumnLayout {
        id: column
        anchors.horizontalCenter: parent.horizontalCenter
        width: Math.min(parent.width, Kirigami.Units.gridUnit * 36)
        spacing: Kirigami.Units.largeSpacing

        SectionTitle {
            text: i18ndc("dev.xarbit.appgrid", "@title:group", "Preview")
            iconName: "view-visible-symbolic"
        }
        HeaderPreview {
            id: preview
            Layout.fillWidth: true
            configuration: root.configuration
            revision: root.revision
            columns: { void root.revision; return root.popup ? Const.POPUP_COLUMNS : root.configuration.gridColumns }
            availability: session.availability
        }
        SettingNote {
            Layout.maximumWidth: -1
            horizontalAlignment: Text.AlignHCenter
            text: i18ndcp("dev.xarbit.appgrid", "@info the launcher's width", "At %1 icon per row", "At %1 icons per row", preview.columns)
        }

        // No title: what the preview shows, right under it.
        Kirigami.FormLayout {
            Layout.fillWidth: true

            // The text the empty search field shows (#212); empty keeps the default,
            // which the field shows as its own placeholder.
            Kirigami.ActionTextField {
                id: searchPlaceholder
                objectName: "searchPlaceholder"
                Kirigami.FormData.label: i18nd("dev.xarbit.appgrid", "Placeholder text:")
                Layout.fillWidth: true
                Layout.minimumWidth: Kirigami.Units.gridUnit * 14
                placeholderText: { void root.revision; return root.configuration.enableSearchCommands
                    ? i18nd("dev.xarbit.appgrid", "Search apps or type ? for commands") : i18nd("dev.xarbit.appgrid", "Search apps") }
                text: { void root.revision; return root.configuration.searchPlaceholder }
                onTextChanged: root.configuration.searchPlaceholder = text
                rightActions: Kirigami.Action {
                    icon.name: "edit-clear"
                    visible: searchPlaceholder.text.length > 0
                    // clear() edits like typing, so the binding stays (LauncherLabelField).
                    onTriggered: searchPlaceholder.clear()
                }
            }

            RowLayout {
                Kirigami.FormData.label: i18nd("dev.xarbit.appgrid", "Buttons in the header:")
                spacing: Kirigami.Units.largeSpacing
                QQC2.CheckBox {
                    objectName: "headerButtonsAuto"
                    text: i18ndc("dev.xarbit.appgrid", "@option:check how many buttons the header shows", "As many as fit")
                    checked: root.stored.auto
                    // Switched off, it starts at what shows now.
                    onToggled: root._save(root.stored.rows, checked, checked ? root.stored.max : Math.min(preview.count, root.ranges.headerButtonsMax.max))
                }
                QQC2.SpinBox {
                    objectName: "headerButtonsMax"
                    enabled: !root.stored.auto
                    from: root.ranges.headerButtonsMax.min
                    to: root.ranges.headerButtonsMax.max
                    value: root.stored.auto ? preview.count : root.stored.max
                    onValueModified: root._save(root.stored.rows, false, value)
                    Accessible.name: i18nd("dev.xarbit.appgrid", "Buttons in the header, at most")
                }
                QQC2.Label {
                    enabled: !root.stored.auto
                    text: i18ndc("dev.xarbit.appgrid", "@label after a number of buttons", "at most")
                }
            }
            SettingNote {
                objectName: "buttonsNote"
                text: root.stored.auto
                    ? i18nd("dev.xarbit.appgrid", "The search field keeps its room. A wider launcher shows more buttons; the rest go into the menu.")
                    : i18nd("dev.xarbit.appgrid", "Many buttons squeeze the search field. The rest go into the menu.")
            }
            QQC2.CheckBox {
                id: showActionLabels
                objectName: "showActionLabels"
                Kirigami.FormData.label: i18nd("dev.xarbit.appgrid", "Labels:")
                text: i18nd("dev.xarbit.appgrid", "Show labels on header buttons")
                checked: { void root.revision; return root.configuration.showActionLabels }
                onToggled: root.configuration.showActionLabels = checked
            }
            QQC2.CheckBox {
                Layout.leftMargin: Kirigami.Units.gridUnit
                enabled: showActionLabels.checked
                text: i18nd("dev.xarbit.appgrid", "Except on the menu button")
                checked: { void root.revision; return root.configuration.hideMenuButtonLabel }
                onToggled: root.configuration.hideMenuButtonLabel = checked
            }
            // Custom icon for the overflow (⋮) menu button (#190).
            RowLayout {
                Kirigami.FormData.label: i18nd("dev.xarbit.appgrid", "Menu button icon:")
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

        HeaderActionsList {
            objectName: "headerActionsList"
            Layout.fillWidth: true
            Layout.topMargin: Kirigami.Units.largeSpacing
            rows: root.stored.rows
            availability: session.availability
            lastInHeader: preview.lastInHeader
            onEdited: rows => root._save(rows, root.stored.auto, root.stored.max)
        }
    }
}
