/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    The About page in the settings pages' own look: AppGrid and its version,
    where to go, the system it runs on - for a bug report -, and who made it.
    Hosts inject the application's KAboutData, the system information
    (SystemActions.systemInfo) and copy it when asked; they scroll the page.
*/

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts

import org.kde.kirigami as Kirigami

PageColumn {
    id: root

    // KAboutData, set up in main.cpp.
    required property var aboutData
    // { appgridVersion, installType, plasmaVersion, sessionType, kfVersion,
    //   qtVersion, os, screens }
    required property var systemInfo
    // Copy the system information, as a bug report takes it.
    signal copyRequested()
    // Open a web page: the host's, through KIO as every other open - its
    // error dialog, the activation token that raises the browser.
    signal openRequested(url url)

    // -- AppGrid --

    RowLayout {
        Layout.fillWidth: true
        Layout.topMargin: Kirigami.Units.largeSpacing
        spacing: Kirigami.Units.gridUnit
        Kirigami.Icon {
            implicitWidth: Kirigami.Units.iconSizes.huge * 1.5
            implicitHeight: implicitWidth
            source: root.aboutData.desktopFileName
            fallback: "view-app-grid-symbolic"
        }
        ColumnLayout {
            Layout.fillWidth: true
            spacing: Kirigami.Units.smallSpacing
            RowLayout {
                spacing: Kirigami.Units.largeSpacing
                Kirigami.Heading {
                    level: 1
                    text: root.aboutData.displayName
                }
                Rectangle {
                    implicitWidth: version.implicitWidth + Kirigami.Units.largeSpacing * 2
                    implicitHeight: version.implicitHeight + Kirigami.Units.smallSpacing
                    radius: height / 2
                    color: Qt.alpha(Kirigami.Theme.highlightColor, 0.15)
                    QQC2.Label {
                        id: version
                        objectName: "aboutVersion"
                        anchors.centerIn: parent
                        text: root.aboutData.version
                        font: Kirigami.Theme.smallFont
                    }
                }
            }
            QQC2.Label {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                text: root.aboutData.shortDescription
            }
            SettingNote {
                Layout.maximumWidth: -1
                text: root.aboutData.copyrightStatement
            }
        }
    }
    Flow {
        Layout.fillWidth: true
        spacing: Kirigami.Units.largeSpacing
        QQC2.Button {
            objectName: "aboutWebsite"
            text: i18ndc("dev.xarbit.appgrid", "@action:button", "Website")
            icon.name: "globe"
            onClicked: root.openRequested(root.aboutData.homepage)
        }
        QQC2.Button {
            objectName: "aboutReportBug"
            text: i18ndc("dev.xarbit.appgrid", "@action:button", "Report a Bug…")
            icon.name: "tools-report-bug"
            onClicked: root.openRequested(root.aboutData.bugAddress)
        }
        QQC2.Button {
            objectName: "aboutLicense"
            text: root._license ? root._license.name : ""
            visible: text.length > 0
            icon.name: "license"
            QQC2.ToolTip.text: i18nd("dev.xarbit.appgrid", "Show the license")
            QQC2.ToolTip.visible: hovered
            QQC2.ToolTip.delay: Kirigami.Units.toolTipDelay
            onClicked: licenseDialog.open()
        }
    }
    readonly property var _license: root.aboutData.licenses.length > 0 ? root.aboutData.licenses[0] : null
    Kirigami.Dialog {
        id: licenseDialog
        objectName: "licenseDialog"
        title: root._license ? root._license.name : ""
        preferredWidth: Kirigami.Units.gridUnit * 34
        preferredHeight: Kirigami.Units.gridUnit * 28
        padding: Kirigami.Units.largeSpacing
        standardButtons: Kirigami.Dialog.Close
        QQC2.Label {
            wrapMode: Text.WordWrap
            textFormat: Text.PlainText
            // Long: only once it is asked for.
            text: licenseDialog.visible && root._license ? root._license.text : ""
        }
    }

    // -- The system --

    component InfoRow: RowLayout {
        id: info
        required property string label
        required property string value
        visible: value.length > 0
        Layout.fillWidth: true
        Layout.leftMargin: Kirigami.Units.largeSpacing
        Layout.rightMargin: Kirigami.Units.largeSpacing
        Layout.topMargin: Kirigami.Units.smallSpacing
        Layout.bottomMargin: Kirigami.Units.smallSpacing
        QQC2.Label {
            Layout.preferredWidth: Kirigami.Units.gridUnit * 8
            Layout.alignment: Qt.AlignTop
            text: info.label
            opacity: 0.75
        }
        QQC2.Label {
            Layout.fillWidth: true
            text: info.value
            textFormat: Text.PlainText
            wrapMode: Text.WordWrap
        }
    }

    SectionTitle {
        text: i18ndc("dev.xarbit.appgrid", "@title:group", "Your System")
        iconName: "computer-symbolic"
    }
    ListFrame {
        Layout.fillWidth: true
        InfoRow {
            Layout.topMargin: Kirigami.Units.largeSpacing
            label: "AppGrid"
            value: root.systemInfo.appgridVersion ?? ""
        }
        InfoRow {
            label: i18ndc("dev.xarbit.appgrid", "@label how the program was installed", "Installed as")
            value: root.systemInfo.installType ?? ""
        }
        InfoRow { label: "Plasma"; value: root.systemInfo.plasmaVersion ?? "" }
        InfoRow {
            label: i18ndc("dev.xarbit.appgrid", "@label Wayland or X11", "Session")
            value: root.systemInfo.sessionType ?? ""
        }
        InfoRow { label: "KDE Frameworks"; value: root.systemInfo.kfVersion ?? "" }
        InfoRow { label: "Qt"; value: root.systemInfo.qtVersion ?? "" }
        InfoRow {
            label: i18ndc("dev.xarbit.appgrid", "@label the operating system", "System")
            value: root.systemInfo.os ?? ""
        }
        InfoRow {
            label: i18ndc("dev.xarbit.appgrid", "@label the monitors", "Screens")
            value: root.systemInfo.screens ?? ""
        }
        Kirigami.Separator { Layout.fillWidth: true; Layout.topMargin: Kirigami.Units.smallSpacing }
        RowLayout {
            Layout.margins: Kirigami.Units.largeSpacing
            SettingNote {
                Layout.maximumWidth: -1
                text: i18nd("dev.xarbit.appgrid", "Please add this to a bug report.")
            }
            QQC2.Button {
                objectName: "copySystemInfo"
                text: i18ndc("dev.xarbit.appgrid", "@action:button", "Copy")
                icon.name: "edit-copy"
                Accessible.name: i18nd("dev.xarbit.appgrid", "Copy System Information")
                onClicked: root.copyRequested()
            }
        }
    }

    // -- Who made it --

    // A list of KAboutPersons.
    component People: ListFrame {
        id: people
        required property var persons
        required property string otherwise // what one without a task did
        Layout.fillWidth: true
        Accessible.role: Accessible.List
        Repeater {
            model: people.persons
            delegate: RowLayout {
                id: person
                required property var modelData
                required property int index
                Layout.fillWidth: true
                Layout.margins: Kirigami.Units.smallSpacing
                Layout.leftMargin: Kirigami.Units.largeSpacing
                spacing: Kirigami.Units.largeSpacing
                Rectangle {
                    implicitWidth: Kirigami.Units.iconSizes.medium
                    implicitHeight: implicitWidth
                    radius: width / 2
                    color: Qt.alpha(Kirigami.Theme.highlightColor, 0.2)
                    QQC2.Label {
                        anchors.centerIn: parent
                        text: person.modelData.name.charAt(0).toUpperCase()
                        font.bold: true
                        Accessible.ignored: true
                    }
                }
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 0
                    QQC2.Label {
                        objectName: "personName" + person.index
                        Layout.fillWidth: true
                        text: person.modelData.name
                        textFormat: Text.PlainText
                        elide: Text.ElideRight
                    }
                    SettingNote {
                        Layout.maximumWidth: -1
                        text: person.modelData.task || people.otherwise
                    }
                }
                QQC2.ToolButton {
                    visible: (person.modelData.webAddress ?? "").toString().length > 0
                    icon.name: "globe"
                    display: QQC2.AbstractButton.IconOnly
                    text: i18ndc("dev.xarbit.appgrid", "@action:button %1 is a person's name", "Open %1's page", person.modelData.name)
                    QQC2.ToolTip.text: text
                    QQC2.ToolTip.visible: hovered
                    QQC2.ToolTip.delay: Kirigami.Units.toolTipDelay
                    onClicked: root.openRequested(person.modelData.webAddress)
                }
            }
        }
    }

    SectionTitle {
        text: i18ndc("dev.xarbit.appgrid", "@title:group", "Made by")
        iconName: "user-symbolic"
    }
    People {
        objectName: "aboutAuthors"
        persons: root.aboutData.authors
        otherwise: i18ndc("dev.xarbit.appgrid", "@info what a person did", "Author")
    }
    SectionTitle {
        visible: root.aboutData.credits.length > 0
        text: i18ndc("dev.xarbit.appgrid", "@title:group", "Thanks to")
        iconName: "emblem-favorite-symbolic"
    }
    People {
        objectName: "aboutCredits"
        visible: root.aboutData.credits.length > 0
        persons: root.aboutData.credits
        otherwise: ""
    }

    // Whose it is not, and why KDE's names are in it (owner, 2026-12-21).
    // The last sentence is KDE's own for its mark (the foot of kde.org).
    SettingNote {
        objectName: "aboutNotKde"
        Layout.maximumWidth: -1
        Layout.topMargin: Kirigami.Units.gridUnit
        Layout.bottomMargin: Kirigami.Units.largeSpacing
        horizontalAlignment: Text.AlignHCenter
        text: i18nd("dev.xarbit.appgrid", "AppGrid is an independent, unofficial project. It is not made, supported or endorsed by KDE. Names such as Plasma, KRunner, Kickoff and Discover are KDE's, and only say what AppGrid works with. KDE® is a registered trademark of KDE e.V.")
    }
}
