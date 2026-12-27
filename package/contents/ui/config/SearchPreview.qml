/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    A search as the Search page's settings make it: "kon" typed, and what it
    finds. The apps are samples.
*/

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts

import org.kde.kirigami as Kirigami

import "../controllers"
import "../js/constants.js" as Const
import "../widgets"

PreviewFrame {
    id: preview

    // { completion, often, byType, hidden, numbers, icons, actions, stars
    //   (the favourites are on), beyond; iconSize, independentTextSize,
    //   reduceGridSpacing, columns }
    required property var look

    Accessible.name: i18ndc("dev.xarbit.appgrid", "@info:whatsthis", "Preview of a search")

    // As large as in the launcher, by its own sizes.
    GridSizes {
        id: sizes
        preset: preview.look.iconSize
        independentTextSize: preview.look.independentTextSize
        reduceGridSpacing: preview.look.reduceGridSpacing
        columns: preview.look.columns
    }
    frameWidth: sizes.rowWidth + 2 * Kirigami.Units.largeSpacing

    readonly property string _typed: "kon"
    // { name, icon, about, hidden, beyond }, the best first. Names of apps
    // are not to translate.
    readonly property var results: {
        const konsole = { name: "Konsole", icon: "utilities-terminal",
                          about: look.byType ? i18ndc("dev.xarbit.appgrid", "@info what a sample app is", "Terminal")
                                             : i18ndc("dev.xarbit.appgrid", "@info a sample app's description", "Command line access") }
        const kontact = { name: "Kontact", icon: "kontact",
                          about: look.byType ? i18ndc("dev.xarbit.appgrid", "@info what a sample app is", "Personal Information Manager")
                                             : i18ndc("dev.xarbit.appgrid", "@info a sample app's description", "Mail, calendar and contacts together") }
        const out = look.often ? [kontact, konsole] : [konsole, kontact]
        if (look.hidden)
            out.push({ name: "Konqueror", icon: "konqueror", hidden: true,
                       about: look.byType ? i18ndc("dev.xarbit.appgrid", "@info what a sample app is", "Web Browser")
                                          : i18ndc("dev.xarbit.appgrid", "@info a sample app's description", "Browse the web and your files") })
        if (look.beyond)
            out.push({ name: "konzept.odt", icon: "x-office-document", beyond: true, about: "~/Documents" })
        return out
    }

    // What is typed, and what it would complete to.
    Rectangle {
        Layout.fillWidth: true
        implicitHeight: typed.implicitHeight + Kirigami.Units.largeSpacing
        radius: Kirigami.Units.cornerRadius
        color: "transparent"
        border.width: 1
        border.color: Kirigami.Theme.highlightColor
        Row {
            x: Kirigami.Units.largeSpacing
            anchors.verticalCenter: parent.verticalCenter
            QQC2.Label {
                id: typed
                text: preview._typed
                font.pointSize: Kirigami.Theme.defaultFont.pointSize * 1.3 * sizes.textScale
                Accessible.ignored: true
            }
            QQC2.Label {
                objectName: "previewCompletion"
                visible: preview.look.completion
                text: preview.results[0].name.substring(preview._typed.length)
                font: typed.font
                opacity: 0.4
                Accessible.ignored: true
            }
        }
    }
    Repeater {
        model: preview.results.length
        delegate: ColumnLayout {
            id: row
            required property int index
            readonly property var result: preview.results[index] ?? { name: "", icon: "", about: "" }
            Layout.fillWidth: true
            spacing: 0
            // Each kind under its name.
            SectionLabel {
                visible: row.index === 0 || !!row.result.beyond
                text: row.result.beyond ? i18ndc("dev.xarbit.appgrid", "@title:group kind of search results", "Files") : i18nd("dev.xarbit.appgrid", "Applications")
                Accessible.ignored: true
            }
            Rectangle {
                Layout.fillWidth: true
                implicitHeight: line.implicitHeight + Kirigami.Units.smallSpacing * 2
                radius: Kirigami.Units.cornerRadius
                color: row.index === 0 ? Qt.alpha(Kirigami.Theme.highlightColor, 0.25) : "transparent"
                RowLayout {
                    id: line
                    anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; margins: Kirigami.Units.largeSpacing }
                    spacing: Kirigami.Units.largeSpacing
                    Rectangle {
                        objectName: "previewNumber" + row.index
                        visible: preview.look.numbers
                        implicitWidth: number.implicitWidth + Kirigami.Units.smallSpacing * 2
                        implicitHeight: number.implicitHeight + Kirigami.Units.smallSpacing
                        radius: Kirigami.Units.cornerRadius
                        color: Qt.alpha(Kirigami.Theme.highlightColor, 0.15)
                        border.width: 1
                        border.color: Qt.alpha(Kirigami.Theme.textColor, 0.2)
                        QQC2.Label {
                            id: number
                            anchors.centerIn: parent
                            text: i18ndc("dev.xarbit.appgrid", "@label keyboard shortcut; %1 is a digit", "Alt+%1", row.index + 1)
                            font: Kirigami.Theme.smallFont
                            Accessible.ignored: true
                        }
                    }
                    Kirigami.Icon {
                        objectName: "previewIcon" + row.index
                        visible: preview.look.icons
                        implicitWidth: sizes.icon
                        implicitHeight: implicitWidth
                        source: row.result.icon
                        fallback: Const.DEFAULT_ICON
                        // A hidden app as the launcher shows it: the icon dimmed,
                        // the name as secondary text (review 2026-12-27, Z2-DS).
                        opacity: row.result.hidden ? Const.HIDDEN_RESULT_OPACITY : 1
                    }
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 0
                        QQC2.Label {
                            text: row.result.name
                            opacity: row.result.hidden ? Const.SECONDARY_TEXT_OPACITY : 1
                            font.pointSize: Kirigami.Theme.defaultFont.pointSize * sizes.textScale
                            Accessible.ignored: true
                        }
                        QQC2.Label {
                            objectName: "previewAbout" + row.index
                            Layout.fillWidth: true
                            text: row.result.about
                            elide: Text.ElideRight
                            font: Kirigami.Theme.smallFont
                            opacity: Const.SECONDARY_TEXT_OPACITY
                            Accessible.ignored: true
                        }
                    }
                    // The favourite's star, and the menu.
                    RowLayout {
                        objectName: "previewActions" + row.index
                        visible: preview.look.actions
                        spacing: Kirigami.Units.largeSpacing
                        Kirigami.Icon {
                            visible: preview.look.stars && !row.result.beyond
                            implicitWidth: Kirigami.Units.iconSizes.small
                            implicitHeight: implicitWidth
                            source: row.index === 0 ? "rating" : "rating-unrated"
                        }
                        Kirigami.Icon {
                            implicitWidth: Kirigami.Units.iconSizes.small
                            implicitHeight: implicitWidth
                            source: "overflow-menu"
                        }
                    }
                }
            }
        }
    }
}
