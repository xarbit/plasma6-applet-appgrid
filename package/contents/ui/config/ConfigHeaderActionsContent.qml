/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Plasmoid-free body of the Header Actions settings page. Hosts inject
    `configuration` (read/write) and `isUniversalBuild`, then place this Item
    inside their own page (giving it a width). The HeaderActionsConfig editor
    round-trips the "id:placement" StringList. Value bindings depend on
    `revision` so a host can force a re-read after revert / load-defaults.
*/

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts

import org.kde.kirigami as Kirigami

import "../js/headeractions.js" as HeaderActions

Item {
    id: root

    // -- Injected context --------------------------------------------------
    property var configuration
    property bool isUniversalBuild: true
    property int revision: 0

    implicitHeight: column.implicitHeight

    // Per-action availability (sleep/hibernate/… the system can't do right now),
    // so the editor can grey those rows out (#194). The session SPI is loaded
    // behind a Loader — reusing the launcher's SessionActions bridge — so a host
    // that can't bring up org.kde.plasma.private.sessions fails this alone and
    // actionAvailability falls back to all-available: no regression, no crash.
    Loader {
        id: sessionLoader
        source: Qt.resolvedUrl("../controllers/SessionActions.qml")
    }
    // Untyped on purpose: naming SessionActions would load the sessions
    // module with this page, which the Loader keeps apart.
    // qmllint disable missing-property
    readonly property var actionAvailability: {
        const sa = sessionLoader.status === Loader.Ready ? sessionLoader.item : null
        return sa ? ({
            "sleep": sa.canSuspend,
            "hibernate": sa.canHibernate,
            "restart": sa.canReboot,
            "shutdown": sa.canShutdown,
            "lock": sa.canLock,
            "logout": sa.canLogout,
            "switchuser": sa.canSwitchUser
        }) : ({})
    }
    // qmllint enable missing-property

    // Centered, capped-width column; content inside it stays left-aligned. The
    // header-action rows are denser than a plain settings form (name + three
    // placement buttons + two reorder buttons), so this page gets a wider cap so
    // the action name keeps a readable width instead of eliding away (#191).
    ColumnLayout {
        id: column
        anchors.horizontalCenter: parent.horizontalCenter
        width: Math.min(parent.width, Kirigami.Units.gridUnit * 32)
        spacing: Kirigami.Units.largeSpacing

        HeaderActionsConfig {
            Layout.fillWidth: true
            Layout.minimumWidth: Kirigami.Units.gridUnit * 22
            actions: { void root.revision; return root.configuration.headerActions }
            universalBuild: root.isUniversalBuild
            availability: root.actionAvailability
            onEdited: newList => root.configuration.headerActions = newList
        }

        QQC2.Label {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            font: Kirigami.Theme.smallFont
            opacity: 0.7
            text: i18nd("dev.xarbit.appgrid",
                "Bar actions appear directly in the launcher header; Menu actions go behind a single ⋮ button (hidden when empty); Off hides the action.")
        }

        Kirigami.Separator { Layout.fillWidth: true }

        QQC2.Label {
            Layout.fillWidth: true
            text: i18nd("dev.xarbit.appgrid", "Custom actions")
            font.bold: true
        }
        QQC2.Label {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            font: Kirigami.Theme.smallFont
            opacity: 0.7
            text: i18nd("dev.xarbit.appgrid",
                "Run your own command from the header — for example to restart the shell. Enable \"In terminal\" for commands that need a terminal window; it uses the launcher's configured shell.")
        }

        CustomHeaderActionsEditor {
            Layout.fillWidth: true
            entries: { void root.revision; return root.configuration.customHeaderActions }
            reloadToken: root.revision
            onEdited: newList => root.configuration.customHeaderActions = newList
        }

        QQC2.CheckBox {
            id: showActionLabels
            text: i18nd("dev.xarbit.appgrid", "Show labels on header buttons")
            checked: { void root.revision; return root.configuration.showActionLabels }
            onToggled: root.configuration.showActionLabels = checked
        }

        QQC2.CheckBox {
            id: hideMenuButtonLabel
            enabled: showActionLabels.checked
            text: i18nd("dev.xarbit.appgrid", "Hide label on the menu button")
            checked: { void root.revision; return root.configuration.hideMenuButtonLabel }
            onToggled: root.configuration.hideMenuButtonLabel = checked
        }

        // Custom icon for the overflow (⋮) menu button — useful when every
        // action is moved into the menu, where the dots read as meaningless (#190).
        RowLayout {
            Layout.fillWidth: true
            spacing: Kirigami.Units.smallSpacing

            QQC2.Label {
                text: i18nd("dev.xarbit.appgrid", "Menu button icon:")
            }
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
            Item { Layout.fillWidth: true }
        }
    }
}
