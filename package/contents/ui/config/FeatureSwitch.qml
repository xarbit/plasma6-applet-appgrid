/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    One feature of the launcher in the list of them (General): its icon and
    name, the KDE technology behind it, a sentence on what it does, and its
    switch. The sentence is read with the switch by a screen reader (review
    2026-12-20, UX N5). A click anywhere on the row switches it.
*/

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts

import org.kde.kirigami as Kirigami

import "../js/constants.js" as Const

QQC2.ItemDelegate {
    id: feature

    required property var configuration
    required property int revision
    // The setting it switches.
    required property string key
    required property string name
    required property string iconName
    // As KDE calls it; none: AppGrid's own.
    property string technology: ""
    required property string description
    property bool switchEnabled: true

    readonly property bool _on: { void revision; return !!configuration[key] }

    Layout.fillWidth: true
    padding: Kirigami.Units.largeSpacing
    down: false
    // The switch has the focus, not the row.
    focusPolicy: Qt.NoFocus
    // Nor is it a button to a screen reader: the switch says it all.
    Accessible.ignored: true
    hoverEnabled: switchEnabled
    onClicked: {
        if (switchEnabled)
            configuration[key] = !_on
    }

    contentItem: RowLayout {
        spacing: Kirigami.Units.largeSpacing * 2

        Kirigami.Icon {
            Layout.leftMargin: Kirigami.Units.smallSpacing
            implicitWidth: Kirigami.Units.iconSizes.smallMedium
            implicitHeight: implicitWidth
            source: feature.iconName
            enabled: feature._on
        }
        ColumnLayout {
            Layout.fillWidth: true
            spacing: Kirigami.Units.smallSpacing
            RowLayout {
                spacing: Kirigami.Units.largeSpacing
                QQC2.Label {
                    text: feature.name
                    font.bold: true
                    enabled: feature._on
                    Accessible.ignored: true
                }
                Rectangle {
                    visible: feature.technology.length > 0
                    implicitWidth: technologyLabel.implicitWidth + Kirigami.Units.largeSpacing * 2
                    implicitHeight: technologyLabel.implicitHeight + Kirigami.Units.smallSpacing
                    radius: height / 2
                    color: Qt.alpha(Kirigami.Theme.highlightColor, 0.15)
                    QQC2.Label {
                        id: technologyLabel
                        objectName: feature.key + "Technology"
                        anchors.centerIn: parent
                        text: feature.technology
                        font: Kirigami.Theme.smallFont
                        Accessible.ignored: true
                    }
                }
            }
            QQC2.Label {
                objectName: feature.key + "Description"
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                font: Kirigami.Theme.smallFont
                opacity: Const.SECONDARY_TEXT_OPACITY
                textFormat: Text.PlainText
                text: feature.description
                Accessible.ignored: true
            }
        }
        QQC2.Switch {
            objectName: feature.key
            enabled: feature.switchEnabled
            checked: feature._on
            Accessible.name: feature.technology.length > 0
                ? i18ndc("dev.xarbit.appgrid", "@option:check %1 is a feature, %2 the KDE technology behind it", "%1 (%2)", feature.name, feature.technology)
                : feature.name
            Accessible.description: feature.description
            onToggled: feature.configuration[feature.key] = checked
        }
    }
}
