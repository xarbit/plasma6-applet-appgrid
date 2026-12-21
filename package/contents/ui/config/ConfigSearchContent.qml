/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Plasmoid-free body of the Search settings page: what a search shows, and
    KDE's search plugins, over a preview of one. Hosts inject `configuration`
    (read/write) and give it their page: it scrolls itself (PreviewPage).
    Value bindings depend on `revision` so a host can force a re-read after
    revert / load-defaults.
*/

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts

import org.kde.kcmutils as KCM
import org.kde.kirigami as Kirigami

PreviewPage {
    id: root

    // -- Injected context --------------------------------------------------
    property var configuration
    property int revision: 0

    // From the usage history: not there without it (General - Features).
    readonly property bool historyOn: { void root.revision; return root.configuration.enableUsageHistory }
    // KDE's search is switched on and off with the features (General).
    readonly property bool beyondApps: { void root.revision; return root.configuration.useExtraRunners }

    compactHeight: Kirigami.Units.gridUnit * 8
    preview: SearchPreview {
        objectName: "searchPreview"
        anchors.fill: parent
        look: {
            void root.revision
            const c = root.configuration
            return { completion: c.searchInlineCompletion, often: root.historyOn && c.searchUsesFrecency, byType: c.searchDescribesByGenericName,
                     hidden: c.searchShowsHidden, numbers: c.showSearchShortcuts, icons: c.searchShowIcons, actions: c.searchShowActions,
                     stars: c.enableFavorites, beyond: root.beyondApps }
        }
    }

    // No title: the search field itself, right under the preview.
    Kirigami.FormLayout {
        Layout.fillWidth: true

        // The text the empty search field shows (#212); empty keeps the default,
        // which the field shows as its own placeholder.
        Kirigami.ActionTextField {
            id: searchPlaceholder
            objectName: "searchPlaceholder"
            Kirigami.FormData.label: i18nd("dev.xarbit.appgrid", "Placeholder text:")
            Layout.fillWidth: true
            Layout.minimumWidth: Kirigami.Units.gridUnit * 14
            placeholderText: { void root.revision; return root.configuration.enableSearchCommands
                ? i18nd("dev.xarbit.appgrid", "Search apps or type ? for commands") : i18nd("dev.xarbit.appgrid", "Search apps") }
            text: { void root.revision; return root.configuration.searchPlaceholder }
            onTextChanged: root.configuration.searchPlaceholder = text
            rightActions: Kirigami.Action {
                icon.name: "edit-clear"
                visible: searchPlaceholder.text.length > 0
                // clear() edits like typing, so the binding stays (LauncherLabelField).
                onTriggered: searchPlaceholder.clear()
            }
        }
    }

    // -- Results --

    SectionTitle {
        text: i18ndc("dev.xarbit.appgrid", "@title:group", "Results")
        iconName: "view-list-details-symbolic"
    }
    GridLayout {
        Layout.alignment: Qt.AlignHCenter
        columns: root.width > Kirigami.Units.gridUnit * 28 ? 2 : 1
        columnSpacing: Kirigami.Units.gridUnit * 2
        rowSpacing: Kirigami.Units.largeSpacing
        QQC2.CheckBox {
            id: searchInlineCompletion
            objectName: "searchInlineCompletion"
            text: i18nd("dev.xarbit.appgrid", "Complete as I type")
            checked: { void root.revision; return root.configuration.searchInlineCompletion }
            onToggled: root.configuration.searchInlineCompletion = checked
            QQC2.ToolTip.text: i18nd("dev.xarbit.appgrid", "Greys the rest of the best matching term after what you've typed (e.g. \"te\" → \"terminal\"); press Tab to accept it.")
            QQC2.ToolTip.visible: hovered
            QQC2.ToolTip.delay: Kirigami.Units.toolTipDelay
        }
        QQC2.CheckBox {
            id: showSearchShortcuts
            objectName: "showSearchShortcuts"
            text: i18nd("dev.xarbit.appgrid", "Alt+number on each result")
            checked: { void root.revision; return root.configuration.showSearchShortcuts }
            onToggled: root.configuration.showSearchShortcuts = checked
            QQC2.ToolTip.text: i18nd("dev.xarbit.appgrid", "Each of the first results gets an Alt+1..9 launch shortcut. Turn this off to hide the badges; the shortcuts still work.")
            QQC2.ToolTip.visible: hovered
            QQC2.ToolTip.delay: Kirigami.Units.toolTipDelay
        }
        QQC2.CheckBox {
            id: searchShowIcons
            objectName: "searchShowIcons"
            text: i18nd("dev.xarbit.appgrid", "Icon on each result")
            checked: { void root.revision; return root.configuration.searchShowIcons }
            onToggled: root.configuration.searchShowIcons = checked
        }
        QQC2.CheckBox {
            id: searchShowActions
            objectName: "searchShowActions"
            text: i18nd("dev.xarbit.appgrid", "Buttons on each result")
            checked: { void root.revision; return root.configuration.searchShowActions }
            onToggled: root.configuration.searchShowActions = checked
            QQC2.ToolTip.text: i18nd("dev.xarbit.appgrid", "The star that adds to the favorites, and more options. Without the buttons, right-click a result.")
            QQC2.ToolTip.visible: hovered
            QQC2.ToolTip.delay: Kirigami.Units.toolTipDelay
        }
        QQC2.CheckBox {
            id: searchUsesFrecency
            objectName: "searchUsesFrecency"
            visible: root.historyOn
            text: i18nd("dev.xarbit.appgrid", "Often used apps first")
            checked: { void root.revision; return root.configuration.searchUsesFrecency }
            onToggled: root.configuration.searchUsesFrecency = checked
            QQC2.ToolTip.text: i18nd("dev.xarbit.appgrid", "Among equally good matches, the apps you used most lately - from AppGrid, Kickoff, KRunner or the task manager - come first. Only the search results; the Most Used grid always sorts this way.")
            QQC2.ToolTip.visible: hovered
            QQC2.ToolTip.delay: Kirigami.Units.toolTipDelay
        }
        QQC2.CheckBox {
            id: searchShowsHidden
            objectName: "searchShowsHidden"
            text: i18nd("dev.xarbit.appgrid", "Hidden apps too")
            checked: { void root.revision; return root.configuration.searchShowsHidden }
            onToggled: root.configuration.searchShowsHidden = checked
            QQC2.ToolTip.text: i18nd("dev.xarbit.appgrid", "Hidden apps stay out of the grid (right-click → Hide Application) and, by default, also out of search results. Turn this on to keep a hidden app findable by name without un-hiding it from the grid.")
            QQC2.ToolTip.visible: hovered
            QQC2.ToolTip.delay: Kirigami.Units.toolTipDelay
        }
        QQC2.CheckBox {
            id: searchAll
            objectName: "searchAll"
            text: i18nd("dev.xarbit.appgrid", "All apps, not only the open tab")
            checked: { void root.revision; return root.configuration.searchAll }
            onToggled: root.configuration.searchAll = checked
        }
    }
    Kirigami.FormLayout {
        Layout.fillWidth: true
        Layout.topMargin: Kirigami.Units.largeSpacing
        ColumnLayout {
            id: about
            readonly property bool byType: { void root.revision; return root.configuration.searchDescribesByGenericName }
            Kirigami.FormData.label: i18nd("dev.xarbit.appgrid", "Describe apps by:")
            Kirigami.FormData.buddyFor: byDescription
            spacing: Kirigami.Units.smallSpacing
            RadioChoice {
                id: byDescription
                objectName: "describeByDescription"
                text: i18ndc("dev.xarbit.appgrid", "@option:radio describe apps by", "Their description")
                chosen: !about.byType
                onPicked: root.configuration.searchDescribesByGenericName = false
            }
            RadioChoice {
                objectName: "describeByType"
                text: i18ndc("dev.xarbit.appgrid", "@option:radio describe apps by", "What they are, for example \"Web Browser\"")
                chosen: about.byType
                onPicked: root.configuration.searchDescribesByGenericName = true
                QQC2.ToolTip.text: i18nd("dev.xarbit.appgrid", "An app that does not say what it is shows its description.")
                QQC2.ToolTip.visible: hovered
                QQC2.ToolTip.delay: Kirigami.Units.toolTipDelay
            }
        }
    }

    // -- Beyond apps --
    // Only which of KDE's plugins run, in KDE's own settings, as Kickoff has
    // it.

    SectionTitle {
        text: i18ndc("dev.xarbit.appgrid", "@title:group", "Beyond Apps")
        iconName: "plugins-symbolic"
    }
    ColumnLayout {
        Layout.alignment: Qt.AlignHCenter
        spacing: Kirigami.Units.largeSpacing
        SettingNote {
            visible: root.beyondApps
            horizontalAlignment: Text.AlignHCenter
            text: i18nd("dev.xarbit.appgrid", "Files, settings, calculations and more, found by KRunner's plugins.")
        }
        // Off: where it went, not a gap (review 2026-12-20, UX S2).
        SettingNote {
            objectName: "searchPluginsOffNote"
            visible: !root.beyondApps
            horizontalAlignment: Text.AlignHCenter
            text: i18nd("dev.xarbit.appgrid", "Search beyond apps is off, so the search finds apps only. You can turn it on under General.")
        }
        QQC2.Button {
            id: searchPlugins
            objectName: "searchPlugins"
            Layout.alignment: Qt.AlignHCenter
            visible: root.beyondApps
            text: i18nd("dev.xarbit.appgrid", "Configure Search Plugins…")
            icon.name: "settings-configure"
            onClicked: KCM.KCMLauncher.openSystemSettings("kcm_plasmasearch")
        }
    }
}
