/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.plasma.components as PlasmaComponents
import org.kde.plasma.extras as PlasmaExtras
import dev.xarbit.appgrid.models

import "../js/constants.js" as Const
import "../js/gridnav.js" as GridNav

ColumnLayout {
    id: hiddenView

    // The controller's LaunchStateStore. The list follows it live, also when
    // another launcher hides or unhides an app.
    required property var launchState
    // The search field, where typing and Up at the top go back to.
    property Item searchField: null

    // The keyboard's way in (review 2026-12-13, F1-05): the list, on its
    // first app; Return unhides the current one.
    function focusList() {
        if (hiddenApps.empty)
            return
        if (hiddenList.currentIndex < 0)
            hiddenList.currentIndex = 0
        hiddenList.forceActiveFocus()
    }

    HiddenAppsModel {
        id: hiddenApps
        launchState: hiddenView.launchState
    }

    anchors.fill: parent
    anchors.margins: Kirigami.Units.largeSpacing * 2
    spacing: 0

    RowLayout {
        Layout.fillWidth: true
        Layout.bottomMargin: Kirigami.Units.largeSpacing * 2

        // A heading, said as one to a screen reader; the Plasma theme's own
        // (review 2026-12-14 second round, F18-DS: a bold, enlarged label).
        PlasmaExtras.Heading {
            objectName: "viewTitle"
            level: 1
            type: PlasmaExtras.Heading.Type.Primary
            text: i18nd("dev.xarbit.appgrid", "Hidden Applications")
            Layout.fillWidth: true
        }

        PlasmaComponents.Button {
            visible: !hiddenApps.empty
            icon.name: "edit-undo"
            text: i18nd("dev.xarbit.appgrid", "Unhide All")
            onClicked: hiddenApps.unhideAll()
        }
    }

    // Empty state
    Item {
        visible: hiddenApps.empty
        Layout.fillWidth: true
        Layout.fillHeight: true

        ColumnLayout {
            anchors.centerIn: parent
            spacing: Kirigami.Units.largeSpacing

            Kirigami.Icon {
                Layout.alignment: Qt.AlignHCenter
                implicitWidth: Kirigami.Units.iconSizes.huge
                implicitHeight: Kirigami.Units.iconSizes.huge
                source: "view-visible"
                opacity: 0.3
            }

            PlasmaComponents.Label {
                Layout.alignment: Qt.AlignHCenter
                text: i18nd("dev.xarbit.appgrid", "No hidden applications")
                opacity: Const.SECONDARY_TEXT_OPACITY
            }

            PlasmaComponents.Label {
                Layout.alignment: Qt.AlignHCenter
                text: i18nd("dev.xarbit.appgrid", "Right-click any app in the grid to hide it")
                font: Kirigami.Theme.smallFont
                opacity: Const.SECONDARY_TEXT_OPACITY
            }
        }
    }

    // Hidden apps list
    PlasmaComponents.ScrollView {
        Layout.fillWidth: true
        Layout.fillHeight: true
        visible: !hiddenApps.empty
        PlasmaComponents.ScrollBar.horizontal.policy: PlasmaComponents.ScrollBar.AlwaysOff

        ListView {
            id: hiddenList
            objectName: "hiddenList"
            // A list for a screen reader, as the grids are (review 2026-12-14, F13-GLM).
            Accessible.role: Accessible.List
            Accessible.name: i18nd("dev.xarbit.appgrid", "Hidden apps")
            // Touch flick tuning shared with the app grids (#234).
            maximumFlickVelocity: Const.FLICK_MAX_VELOCITY
            flickDeceleration: Const.FLICK_DECELERATION
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            model: hiddenApps
            keyNavigationEnabled: true
            Keys.onReturnPressed: _unhideCurrent()
            Keys.onEnterPressed: _unhideCurrent()
            Keys.onUpPressed: function(event) {
                if (currentIndex <= 0 && hiddenView.searchField)
                    hiddenView.searchField.forceActiveFocus()
                else
                    decrementCurrentIndex()
            }
            Keys.onPressed: event => event.accepted = GridNav.typeIntoField(event, hiddenView.searchField)
            function _unhideCurrent() {
                if (currentIndex >= 0)
                    hiddenApps.unhide(hiddenApps.storageIdAt(currentIndex))
            }

            delegate: PlasmaComponents.ItemDelegate {
                id: hiddenDelegate
                highlighted: ListView.isCurrentItem && hiddenList.activeFocus
                width: hiddenList.width
                height: Kirigami.Units.iconSizes.medium + Kirigami.Units.smallSpacing * 2
                required property string storageId
                required property string name
                required property string iconName
                required property string genericName

                // The row's text is in Labels: name it for a screen reader
                // (review 2026-12-13, F1-06).
                Accessible.name: hiddenDelegate.name
                Accessible.description: hiddenDelegate.genericName
                Accessible.role: Accessible.ListItem

                contentItem: RowLayout {
                    spacing: Kirigami.Units.largeSpacing

                    Kirigami.Icon {
                        implicitWidth: Kirigami.Units.iconSizes.medium
                        implicitHeight: Kirigami.Units.iconSizes.medium
                        source: hiddenDelegate.iconName || Const.DEFAULT_ICON
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 0

                        PlasmaComponents.Label {
                            Layout.fillWidth: true
                            textFormat: Text.PlainText
                            text: hiddenDelegate.name
                            elide: Text.ElideRight
                        }

                        PlasmaComponents.Label {
                            Layout.fillWidth: true
                            visible: text.length > 0
                            textFormat: Text.PlainText
                            text: hiddenDelegate.genericName
                            font: Kirigami.Theme.smallFont
                            opacity: Const.SECONDARY_TEXT_OPACITY
                            elide: Text.ElideRight
                        }
                    }

                    PlasmaComponents.ToolButton {
                        objectName: "unhideButton"
                        icon.name: "view-visible"
                        PlasmaComponents.ToolTip.text: i18nd("dev.xarbit.appgrid", "Unhide")
                        // Which app: every row's button said only "Unhide"
                        // (review 2026-12-14 second round, F14-DS).
                        Accessible.name: i18ndc("dev.xarbit.appgrid", "@action:button %1 is an app's name", "Unhide %1", hiddenDelegate.name)
                        PlasmaComponents.ToolTip.visible: hovered
                        PlasmaComponents.ToolTip.delay: Kirigami.Units.toolTipDelay
                        onClicked: hiddenApps.unhide(hiddenDelegate.storageId)
                    }
                }
            }
        }
    }

    PlasmaComponents.Label {
        Layout.fillWidth: true
        Layout.topMargin: Kirigami.Units.largeSpacing
        visible: !hiddenApps.empty
        text: i18ndp("dev.xarbit.appgrid", "%1 hidden application", "%1 hidden applications", hiddenApps.count)
        font: Kirigami.Theme.smallFont
        opacity: Const.SECONDARY_TEXT_OPACITY
        horizontalAlignment: Text.AlignHCenter
    }
}
