/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Plasmoid-free body of the Hidden Apps settings page: an info line, a filter
    field, an "Unhide All" button and the scrollable list of hidden apps with a
    per-row unhide button. Hosts inject the controller's launch state store and
    size this ColumnLayout. The list follows the store live (also another
    launcher's hides) and unhides there, so every launcher sees it at once.

    (The plasmoid wrapper kept "Unhide All" in the ScrollViewKCM page header;
    here it lives inline so the same body works for the daemon window too.)
*/

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts

import org.kde.kirigami as Kirigami
import dev.xarbit.appgrid.models

import "../widgets"
import "../js/constants.js" as Const

ColumnLayout {
    id: root

    // -- Injected context --------------------------------------------------
    // The controller's LaunchStateStore.
    property var launchState

    spacing: Kirigami.Units.smallSpacing

    // Apps unhidden on this page since the host last committed: a host with
    // Apply/Cancel (the daemon's settings window) hides them again on Cancel
    // or Reset. Only this page's unhides - a right-click "Hide" in the grid
    // meanwhile is not undone.
    property var unhiddenHere: []

    function unhide(storageIds) {
        if (!launchState)
            return
        const hidden = launchState.hiddenApps
        const fresh = storageIds.filter(sid => hidden.indexOf(sid) >= 0 && unhiddenHere.indexOf(sid) < 0)
        unhiddenHere = unhiddenHere.concat(fresh)
        // Each id it was given - not "all" because it was given several
        // (review 2026-12-13, F1-14).
        for (const sid of Array.from(storageIds)) // a copy: it may be the live list
            hiddenApps.unhide(sid)
    }
    // Cancel / Reset: hide again what this page unhid.
    function restoreUnhidden() {
        if (!launchState || unhiddenHere.length === 0)
            return
        const hidden = launchState.hiddenApps.slice()
        for (const sid of unhiddenHere)
            if (hidden.indexOf(sid) < 0)
                hidden.push(sid)
        unhiddenHere = []
        launchState.hiddenApps = hidden
    }
    // Apply / OK: the unhides stand.
    function commitUnhidden() {
        unhiddenHere = []
    }

    HiddenAppsModel {
        id: hiddenApps
        launchState: root.launchState
        filter: filterField.text
    }

    // -- Header: info, filter, Unhide All ----------------------------------
    QQC2.Label {
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        font: Kirigami.Theme.smallFont
        opacity: 0.7
        text: i18nd("dev.xarbit.appgrid", "Right-click any app in the grid to hide it, or type h: in the search bar.")
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: Kirigami.Units.smallSpacing

        Kirigami.SearchField {
            id: filterField
            Layout.fillWidth: true
            enabled: !hiddenApps.empty
            placeholderText: i18nd("dev.xarbit.appgrid", "Filter hidden apps…")
        }
        QQC2.Button {
            text: i18nd("dev.xarbit.appgrid", "Unhide All")
            icon.name: "edit-undo"
            enabled: !hiddenApps.empty
            onClicked: root.unhide(root.launchState ? root.launchState.hiddenApps : [])
        }
    }

    // -- Scrollable list (with empty / no-match states) --------------------
    QQC2.ScrollView {
        Layout.fillWidth: true
        Layout.fillHeight: true
        clip: true

        ListView {
            id: hiddenList
            // A list for a screen reader, as the grids are (review 2026-12-14, F13-GLM).
            Accessible.role: Accessible.List
            Accessible.name: i18nd("dev.xarbit.appgrid", "Hidden apps")
            model: hiddenApps
            spacing: 0
            reuseItems: true

            EmptyStateMessage {
                anchors.centerIn: parent
                width: parent.width - Kirigami.Units.gridUnit * 4
                visible: hiddenApps.empty
                iconSource: "view-visible"
                text: i18nd("dev.xarbit.appgrid", "No hidden applications")
            }

            EmptyStateMessage {
                anchors.centerIn: parent
                width: parent.width - Kirigami.Units.gridUnit * 4
                visible: !hiddenApps.empty && hiddenApps.count === 0
                iconSource: "system-search-symbolic"
                text: i18nd("dev.xarbit.appgrid", "No matches")
            }

            delegate: QQC2.ItemDelegate {
                id: hiddenDelegate
                width: hiddenList.width
                required property string storageId
                required property string name
                required property string iconName
                // An uninstalled app is only its id in the list: said so,
                // and taken off the list rather than "unhidden".
                required property bool installed

                contentItem: RowLayout {
                    spacing: Kirigami.Units.largeSpacing

                    Kirigami.Icon {
                        implicitWidth: Kirigami.Units.iconSizes.smallMedium
                        implicitHeight: Kirigami.Units.iconSizes.smallMedium
                        source: hiddenDelegate.iconName || Const.DEFAULT_ICON
                    }
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 0
                        QQC2.Label {
                            Layout.fillWidth: true
                            textFormat: Text.PlainText
                            text: hiddenDelegate.name
                            elide: Text.ElideRight
                        }
                        QQC2.Label {
                            Layout.fillWidth: true
                            text: i18ndc("dev.xarbit.appgrid", "@info a hidden app that is no longer installed", "Not installed")
                            visible: !hiddenDelegate.installed
                            textFormat: Text.PlainText
                            font: Kirigami.Theme.smallFont
                            opacity: Const.SECONDARY_TEXT_OPACITY
                        }
                        QQC2.Label {
                            Layout.fillWidth: true
                            // The id, when the name isn't just the id again.
                            visible: hiddenDelegate.name !== hiddenDelegate.storageId
                            text: hiddenDelegate.storageId
                            textFormat: Text.PlainText
                            font: Kirigami.Theme.smallFont
                            opacity: Const.SECONDARY_TEXT_OPACITY
                            elide: Text.ElideRight
                        }
                    }
                    QQC2.ToolButton {
                        objectName: "unhideButton"
                        icon.name: hiddenDelegate.installed ? "view-visible" : "list-remove"
                        QQC2.ToolTip.text: hiddenDelegate.installed
                            ? i18nd("dev.xarbit.appgrid", "Unhide")
                            : i18nd("dev.xarbit.appgrid", "Remove from list")
                        // Which app: every row's button said only "Unhide"
                        // (review 2026-12-14 second round, F14-DS).
                        Accessible.name: hiddenDelegate.installed
                            ? i18ndc("dev.xarbit.appgrid", "@action:button %1 is an app's name", "Unhide %1", hiddenDelegate.name)
                            : i18ndc("dev.xarbit.appgrid", "@action:button %1 is an app's id", "Remove %1 from the list", hiddenDelegate.name)
                        QQC2.ToolTip.visible: hovered
                        QQC2.ToolTip.delay: Kirigami.Units.toolTipDelay
                        onClicked: root.unhide([hiddenDelegate.storageId])
                    }
                }
            }
        }
    }
}
