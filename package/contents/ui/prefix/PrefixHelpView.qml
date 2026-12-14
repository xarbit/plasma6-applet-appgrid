/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.plasma.components as PlasmaComponents

import "../widgets"
import "../js/themecolors.js" as ThemeColors

ScrollableColumn {
    PlasmaComponents.Label {
        text: i18nd("dev.xarbit.appgrid", "Quick Commands")
        font.bold: true
        font.pointSize: Kirigami.Theme.defaultFont.pointSize * 1.3
        Layout.bottomMargin: Kirigami.Units.largeSpacing * 2
    }

    Repeater {
        model: [
            { section: i18nd("dev.xarbit.appgrid", "Run") },
            { prefix: "t:", icon: "utilities-terminal", title: i18nd("dev.xarbit.appgrid", "Terminal"), example: "t:htop" },
            { prefix: ":",  icon: "system-run",         title: i18nd("dev.xarbit.appgrid", "Run Command"), example: ":xdg-open ." },

            { section: i18nd("dev.xarbit.appgrid", "Browse") },
            { prefix: "/",  icon: "folder-open",        title: i18nd("dev.xarbit.appgrid", "Browse Files"), example: "/usr/bin" },
            { prefix: "~/", icon: "folder-home",        title: i18nd("dev.xarbit.appgrid", "Browse Home"), example: "~/Documents" },

            { section: i18nd("dev.xarbit.appgrid", "Tools") },
            { prefix: "i:", icon: "documentinfo",       title: i18nd("dev.xarbit.appgrid", "System Info"), example: "i:" },
            { prefix: "h:", icon: "view-hidden",        title: i18nd("dev.xarbit.appgrid", "Hidden Apps"), example: "h:" },
            { prefix: "?",  icon: "help-hint",          title: i18nd("dev.xarbit.appgrid", "This Help"), example: "" }
        ]

        delegate: Item {
            id: helpEntry
            required property var modelData
            Layout.fillWidth: true
            implicitHeight: helpEntry.modelData.section
                ? sectionLabel.implicitHeight + Kirigami.Units.largeSpacing * 2
                : commandRow.implicitHeight + Kirigami.Units.largeSpacing * 2

            PlasmaComponents.Label {
                id: sectionLabel
                visible: !!helpEntry.modelData.section
                anchors {
                    left: parent.left
                    bottom: parent.bottom
                    bottomMargin: Kirigami.Units.smallSpacing
                }
                text: helpEntry.modelData.section || ""
                font.pointSize: Kirigami.Theme.smallFont.pointSize
                font.bold: true
                opacity: 0.7 // dimmed, still readable (WCAG AA; review 2026-12-14, Z5-DS)
                font.capitalization: Font.AllUppercase
            }

            RowLayout {
                id: commandRow
                visible: !helpEntry.modelData.section
                anchors {
                    left: parent.left
                    right: parent.right
                    verticalCenter: parent.verticalCenter
                }
                spacing: Kirigami.Units.largeSpacing

                Kirigami.Icon {
                    implicitWidth: Kirigami.Units.iconSizes.smallMedium
                    implicitHeight: Kirigami.Units.iconSizes.smallMedium
                    source: helpEntry.modelData.icon || ""
                    opacity: 0.6
                }

                Rectangle {
                    implicitWidth: Math.max(Kirigami.Units.gridUnit * 2.5,
                                            prefixText.implicitWidth + Kirigami.Units.largeSpacing)
                    implicitHeight: prefixText.implicitHeight + Kirigami.Units.smallSpacing * 2
                    radius: Kirigami.Units.cornerRadius
                    color: ThemeColors.tint(Kirigami.Theme.highlightColor, 0.15)

                    PlasmaComponents.Label {
                        id: prefixText
                        anchors.centerIn: parent
                        text: helpEntry.modelData.prefix || ""
                        font.family: Kirigami.Theme.fixedWidthFont.family
                        font.bold: true
                    }
                }

                PlasmaComponents.Label {
                    text: helpEntry.modelData.title || ""
                    Layout.fillWidth: true
                }

                PlasmaComponents.Label {
                    visible: (helpEntry.modelData.example || "").length > 0
                    text: helpEntry.modelData.example || ""
                    font.family: Kirigami.Theme.fixedWidthFont.family
                    font.pointSize: Kirigami.Theme.smallFont.pointSize
                    opacity: 0.7 // dimmed, still readable (WCAG AA; review 2026-12-14, Z5-DS)
                }
            }

            HorizontalDivider {
                visible: !helpEntry.modelData.section
                anchors.bottom: parent.bottom
                anchors.left: parent.left
                anchors.right: parent.right
            }
        }
    }

    PlasmaComponents.Label {
        Layout.fillWidth: true
        Layout.topMargin: Kirigami.Units.largeSpacing
        text: i18nd("dev.xarbit.appgrid", "Alt+1 – Alt+9 launches search results instantly")
        font: Kirigami.Theme.smallFont
        opacity: 0.7 // dimmed, still readable (WCAG AA; review 2026-12-14, Z5-DS)
        horizontalAlignment: Text.AlignHCenter
    }
}
