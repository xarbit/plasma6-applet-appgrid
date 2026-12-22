/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Plasmoid-free body of the Hidden Apps settings page: the hidden apps in
    a list with their number, a filter and "Show All Again" on top, each with
    a button to show it again. Hosts inject the controller's launch state
    store and size this ColumnLayout. The list follows the store live (also
    another launcher's hides) and unhides there, so every launcher sees it at
    once.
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

    // h: in the search is gone (9a4c2f2a): this page is where they are.
    SettingNote {
        objectName: "hideHowNote"
        // Laid out by its own columns: no width cap.
        Layout.maximumWidth: -1
        Layout.bottomMargin: Kirigami.Units.smallSpacing
        text: i18nd("dev.xarbit.appgrid", "Hide an app with a right click on it in the grid. The hidden ones are listed here.")
    }

    // -- The list, with its count, filter and Show All Again on top --------
    ListFrame {
        Layout.fillWidth: true
        Layout.fillHeight: true

        QQC2.Control {
            Layout.fillWidth: true
            padding: Kirigami.Units.smallSpacing
            // As a list's header in Kirigami (InlineViewHeader), which takes
            // no search field that stays.
            background: Rectangle {
                color: Qt.tint(Kirigami.Theme.backgroundColor, Qt.alpha(Kirigami.Theme.textColor, 0.03))
                Kirigami.Separator { anchors { left: parent.left; right: parent.right; bottom: parent.bottom } }
            }
            contentItem: RowLayout {
                spacing: Kirigami.Units.smallSpacing
                Kirigami.Heading {
                    objectName: "hiddenCount"
                    Layout.fillWidth: true
                    Layout.leftMargin: Kirigami.Units.smallSpacing
                    level: 2
                    elide: Text.ElideRight
                    readonly property int number: root.launchState ? root.launchState.hiddenApps.length : 0
                    text: number === 0 ? i18ndc("dev.xarbit.appgrid", "@title:group", "Hidden apps")
                                       : i18ndcp("dev.xarbit.appgrid", "@title:group", "%1 hidden app", "%1 hidden apps", number)
                }
                Kirigami.SearchField {
                    id: filterField
                    Layout.preferredWidth: Kirigami.Units.gridUnit * 10
                    enabled: !hiddenApps.empty
                    placeholderText: i18nd("dev.xarbit.appgrid", "Filter hidden apps…")
                }
                QQC2.ToolButton {
                    objectName: "unhideAll"
                    text: i18ndc("dev.xarbit.appgrid", "@action:button", "Show All Again")
                    icon.name: "view-visible"
                    enabled: !hiddenApps.empty
                    onClicked: root.unhide(root.launchState ? root.launchState.hiddenApps : [])
                }
            }
        }

        QQC2.ScrollView {
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true

            ListView {
                id: hiddenList
                objectName: "hiddenList"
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
                            implicitWidth: Kirigami.Units.iconSizes.medium
                            implicitHeight: implicitWidth
                            enabled: hiddenDelegate.installed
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
                                text: i18ndc("dev.xarbit.appgrid", "@info a hidden app that is no longer installed", "Not installed any more")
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
                        QQC2.Button {
                            objectName: "unhideButton"
                            icon.name: hiddenDelegate.installed ? "view-visible" : "list-remove"
                            text: hiddenDelegate.installed
                                ? i18ndc("dev.xarbit.appgrid", "@action:button a hidden app is shown again", "Show Again")
                                : i18ndc("dev.xarbit.appgrid", "@action:button an uninstalled app goes from the list of hidden ones", "Forget")
                            // Which app: every row's button said the same (review
                            // 2026-12-14 second round, F14-DS).
                            Accessible.name: hiddenDelegate.installed
                                ? i18ndc("dev.xarbit.appgrid", "@action:button %1 is an app's name", "Show %1 again", hiddenDelegate.name)
                                : i18ndc("dev.xarbit.appgrid", "@action:button %1 is an app's id", "Forget %1", hiddenDelegate.name)
                            onClicked: root.unhide([hiddenDelegate.storageId])
                        }
                    }
                }
            }
        }
    }
}
