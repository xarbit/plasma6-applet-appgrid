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

import "../widgets"
import "../js/constants.js" as Const
import "../js/prefixmodes.js" as PrefixModes
import "../js/themecolors.js" as ThemeColors

ScrollableColumn {
    // A heading, said as one to a screen reader; the Plasma theme's own
    // (review 2026-12-14 second round, F18-DS: a bold, enlarged label).
    PlasmaExtras.Heading {
        objectName: "viewTitle"
        level: 1
        type: PlasmaExtras.Heading.Type.Primary
        text: i18nd("dev.xarbit.appgrid", "Quick Commands")
        Layout.bottomMargin: Kirigami.Units.largeSpacing * 2
    }

    Repeater {
        objectName: "helpEntries"
        // The triggers come from prefixmodes.js, what the search matches.
        model: [
            { section: i18nd("dev.xarbit.appgrid", "Run") },
            { prefix: PrefixModes.PREFIX.TERMINAL, icon: "utilities-terminal", title: i18nd("dev.xarbit.appgrid", "Terminal"), example: "htop" },
            { prefix: PrefixModes.PREFIX.COMMAND, icon: "system-run", title: i18nd("dev.xarbit.appgrid", "Run Command"), example: "xdg-open ." },

            { section: i18nd("dev.xarbit.appgrid", "Browse") },
            { prefix: PrefixModes.PREFIX.FILES, icon: "folder-open", title: i18nd("dev.xarbit.appgrid", "Browse Files"), example: "usr/bin" },
            { prefix: PrefixModes.PREFIX.HOME, icon: "folder-home", title: i18nd("dev.xarbit.appgrid", "Browse Home"), example: "Documents" },

            { section: i18nd("dev.xarbit.appgrid", "Tools") },
            { prefix: PrefixModes.PREFIX.INFO, icon: "documentinfo", title: i18nd("dev.xarbit.appgrid", "System Info"), example: "" },
            { prefix: PrefixModes.PREFIX.HIDDEN, icon: "view-hidden", title: i18nd("dev.xarbit.appgrid", "Hidden Apps"), example: "" },
            { prefix: PrefixModes.PREFIX.HELP, icon: "help-hint", title: i18nd("dev.xarbit.appgrid", "This Help"), example: null }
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
                opacity: Const.SECONDARY_TEXT_OPACITY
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

                // The example typed: the prefix and its argument (none for
                // the help itself).
                PlasmaComponents.Label {
                    visible: typeof helpEntry.modelData.example === "string"
                    text: visible ? helpEntry.modelData.prefix + helpEntry.modelData.example : ""
                    font.family: Kirigami.Theme.fixedWidthFont.family
                    font.pointSize: Kirigami.Theme.smallFont.pointSize
                    opacity: Const.SECONDARY_TEXT_OPACITY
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
        opacity: Const.SECONDARY_TEXT_OPACITY
        horizontalAlignment: Text.AlignHCenter
    }
}
