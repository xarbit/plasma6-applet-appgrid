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
import "../js/sysinfoformat.js" as SysInfoFormat
import "../js/richtext.js" as RichText
import "../js/gridnav.js" as GridNav

ScrollableColumn {
    id: infoView

    // Only flick when the content overflows; otherwise the Flickable steals the
    // press-drag and the SelectableLabel values can't be selected.
    interactive: contentHeight > height

    // Injected from the boundary (see inner-widget-decoupling-plan.md).
    // A provider function, called once when this view is built (it's only
    // instantiated on the i: info prefix), so the underlying /proc + os-release
    // reads stay off the launcher's open path (#200).
    required property var sysInfoProvider
    readonly property var sysInfo: infoView.sysInfoProvider ? infoView.sysInfoProvider() : ({})
    required property var updateChecker
    // Puts text on the clipboard: copyText(text) (SystemActions).
    property var clipboard: null

    // A heading, said as one to a screen reader; the Plasma theme's own
    // (review 2026-12-14 second round, F18-DS: a bold, enlarged label).
    PlasmaExtras.Heading {
        objectName: "viewTitle"
        level: 1
        type: PlasmaExtras.Heading.Type.Primary
        text: i18nd("dev.xarbit.appgrid", "System Information")
        Layout.bottomMargin: Kirigami.Units.largeSpacing * 2
    }

    Repeater {
        model: [
            { label: "AppGrid",  value: infoView.sysInfo.appgridVersion || "", checkUpdates: true },
            { label: i18nd("dev.xarbit.appgrid", "Install"),  value: infoView.sysInfo.installType || "" },
            { label: i18nd("dev.xarbit.appgrid", "Variant"),  value: infoView.sysInfo.variant || "" },
            { label: i18nd("dev.xarbit.appgrid", "Session"),  value: infoView.sysInfo.sessionType || "" },
            { label: "Plasma",   value: infoView.sysInfo.plasmaVersion || "" },
            { label: "KF",       value: infoView.sysInfo.kfVersion || "" },
            { label: "Qt",       value: infoView.sysInfo.qtVersion || "" },
            { label: "OS",       value: infoView.sysInfo.os || "" },
            { label: i18nd("dev.xarbit.appgrid", "Screens"),  value: infoView.sysInfo.screens || "" }
        ]

        delegate: Item {
            id: infoEntry
            required property var modelData
            Layout.fillWidth: true
            implicitHeight: infoRow.implicitHeight + Kirigami.Units.largeSpacing * 2

            RowLayout {
                id: infoRow
                anchors {
                    left: parent.left
                    right: parent.right
                    verticalCenter: parent.verticalCenter
                }
                spacing: Kirigami.Units.largeSpacing

                PlasmaComponents.Label {
                    text: infoEntry.modelData.label
                    font.bold: true
                    opacity: Const.SECONDARY_TEXT_OPACITY
                    Layout.preferredWidth: Kirigami.Units.gridUnit * 5
                }

                // Selectable so a single value can be copied on its own; the
                // Copy button below still grabs the whole block.
                Kirigami.SelectableLabel {
                    textFormat: Text.PlainText
                    text: infoEntry.modelData.value
                    font.family: Kirigami.Theme.fixedWidthFont.family
                    Layout.fillWidth: true
                    wrapMode: Text.NoWrap
                }
                PlasmaComponents.ToolButton {
                    id: checkUpdatesButton
                    // What the last press got back: "", "checking", "current"
                    // or "failed" - a press always answers (review 2026-12-13,
                    // D12-DS).
                    property string answer: ""
                    visible: infoEntry.modelData.checkUpdates === true
                             && !!infoView.updateChecker
                    icon.name: answer === "checking" ? "view-refresh"
                             : answer === "failed" ? "dialog-warning"
                             : "system-software-update"
                    text: infoView.updateChecker && infoView.updateChecker.hasUpdate === true
                          ? i18nd("dev.xarbit.appgrid", "Update %1 available",
                                  RichText.neutralize(infoView.updateChecker.latestVersion))
                          : answer === "checking" ? i18nd("dev.xarbit.appgrid", "Checking…")
                          : answer === "current" ? i18nd("dev.xarbit.appgrid", "AppGrid is up to date")
                          : answer === "failed" ? i18nd("dev.xarbit.appgrid", "Could not check for updates")
                          : i18nd("dev.xarbit.appgrid", "Check for updates")
                    display: PlasmaComponents.AbstractButton.TextBesideIcon
                    PlasmaComponents.ToolTip.text: infoView.updateChecker && infoView.updateChecker.hasUpdate === true
                        ? i18nd("dev.xarbit.appgrid",
                                "Click to open release notes for %1",
                                RichText.neutralize(infoView.updateChecker.latestVersion))
                        : i18nd("dev.xarbit.appgrid",
                                "Force an immediate check against the AppGrid website (bypasses the 24h schedule).")
                    PlasmaComponents.ToolTip.visible: hovered
                    PlasmaComponents.ToolTip.delay: Kirigami.Units.toolTipDelay
                    onClicked: {
                        if (!infoView.updateChecker) return
                        if (infoView.updateChecker.hasUpdate === true) {
                            infoView.updateChecker.openReleasePage()
                        } else if (checkUpdatesButton.answer !== "checking") {
                            checkUpdatesButton.answer = "checking"
                            infoView.updateChecker.checkNow()
                        }
                    }
                    Connections {
                        target: infoView.updateChecker
                        function onCheckFinished(ok) {
                            if (checkUpdatesButton.answer !== "checking")
                                return
                            checkUpdatesButton.answer = ok ? "current" : "failed"
                            answerShown.restart()
                        }
                    }
                    Timer {
                        id: answerShown
                        interval: 5000
                        onTriggered: checkUpdatesButton.answer = ""
                    }
                }
            }

            HorizontalDivider {
                anchors.bottom: parent.bottom
                anchors.left: parent.left
                anchors.right: parent.right
            }
        }
    }

    // The keyboard's way in (F1-05): the copy button, the page's purpose.
    function focusFirst() { copyButton.forceActiveFocus(Qt.TabFocusReason) }

    PlasmaComponents.Button {
        id: copyButton
        Layout.alignment: Qt.AlignHCenter
        Layout.topMargin: Kirigami.Units.largeSpacing
        Keys.onReturnPressed: clicked()
        Keys.onEnterPressed: clicked()
        Keys.onUpPressed: if (infoView.returnFocusTo) infoView.returnFocusTo.forceActiveFocus()
        Keys.onPressed: event => event.accepted = GridNav.typeIntoField(event, infoView.returnFocusTo)
        objectName: "copyButton"
        icon.name: copyTimer.running ? "dialog-ok-apply" : "edit-copy"
        text: copyTimer.running
            ? i18nd("dev.xarbit.appgrid", "Copied!")
            : i18nd("dev.xarbit.appgrid", "Copy to Clipboard")
        onClicked: {
            if (!infoView.clipboard)
                return
            infoView.clipboard.copyText(SysInfoFormat.clipboardText(infoView.sysInfo))
            copyTimer.start()
        }

        Timer {
            id: copyTimer
            interval: 2000
        }

    }

    PlasmaComponents.Label {
        Layout.fillWidth: true
        Layout.topMargin: Kirigami.Units.smallSpacing
        text: i18nd("dev.xarbit.appgrid", "Include this info when reporting issues on GitHub")
        font: Kirigami.Theme.smallFont
        opacity: Const.SECONDARY_TEXT_OPACITY
        horizontalAlignment: Text.AlignHCenter
    }
}
