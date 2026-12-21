/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Plasmoid-free body of the Search settings page: the search field, the
    results and KDE's search plugins. Hosts inject
    `configuration` (read/write) and place this FormLayout inside their own
    scrollable page.
    Value bindings depend on `revision` so a host can force a re-read after
    revert / load-defaults.
*/

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts

import org.kde.kcmutils as KCM
import org.kde.kirigami as Kirigami

Kirigami.FormLayout {
    id: root

    // -- Injected context --------------------------------------------------
    property var configuration
    property int revision: 0

    // -- Search --

    SectionTitle {
        text: i18ndc("dev.xarbit.appgrid", "@title:group", "Search")
        iconName: "search-symbolic"
    }
    // The text the empty search field shows (#212); empty keeps the default,
    // which the field shows as its own placeholder.
    Kirigami.ActionTextField {
        id: searchPlaceholder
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

    QQC2.CheckBox {
        id: searchAll
        text: i18nd("dev.xarbit.appgrid", "Search all apps, not only the open tab")
        checked: { void root.revision; return root.configuration.searchAll }
        onToggled: root.configuration.searchAll = checked
    }
    QQC2.CheckBox {
        id: searchInlineCompletion
        text: i18nd("dev.xarbit.appgrid", "Show inline completion as you type")
        checked: { void root.revision; return root.configuration.searchInlineCompletion }
        onToggled: root.configuration.searchInlineCompletion = checked
        QQC2.ToolTip.text: i18nd("dev.xarbit.appgrid",
            "Greys the rest of the best matching term after what you've typed (e.g. \"te\" → \"terminal\"); press Tab to accept it.")
        QQC2.ToolTip.visible: hovered
        QQC2.ToolTip.delay: Kirigami.Units.toolTipDelay
    }

    // -- Results --

    SectionTitle {
        text: i18ndc("dev.xarbit.appgrid", "@title:group", "Results")
        iconName: "view-list-details-symbolic"
    }
    QQC2.CheckBox {
        id: searchUsesFrecency
        objectName: "searchUsesFrecency"
        // From the usage history: not there without it (General - Features).
        visible: { void root.revision; return root.configuration.enableUsageHistory }
        text: i18nd("dev.xarbit.appgrid", "Show apps you use often first")
        checked: { void root.revision; return root.configuration.searchUsesFrecency }
        onToggled: root.configuration.searchUsesFrecency = checked
        QQC2.ToolTip.text: i18nd("dev.xarbit.appgrid",
            "Among equally good matches, the apps you used most lately - from AppGrid, Kickoff, KRunner or the task manager - come first. Only the search results; the Most Used grid always sorts this way.")
        QQC2.ToolTip.visible: hovered
        QQC2.ToolTip.delay: Kirigami.Units.toolTipDelay
    }

    QQC2.CheckBox {
        id: searchDescribesByGenericName
        text: i18nd("dev.xarbit.appgrid", "Describe apps by their type (for example \"Web Browser\")")
        checked: { void root.revision; return root.configuration.searchDescribesByGenericName }
        onToggled: root.configuration.searchDescribesByGenericName = checked
        QQC2.ToolTip.text: i18nd("dev.xarbit.appgrid",
            "Below each app in the search results, show its generic name (\"Web Browser\") rather than its comment, which can be a long sentence. Where an app has no generic name, the comment is shown.")
        QQC2.ToolTip.visible: hovered
        QQC2.ToolTip.delay: Kirigami.Units.toolTipDelay
    }

    QQC2.CheckBox {
        id: searchShowsHidden
        text: i18nd("dev.xarbit.appgrid", "Show hidden applications in search results")
        checked: { void root.revision; return root.configuration.searchShowsHidden }
        onToggled: root.configuration.searchShowsHidden = checked
        QQC2.ToolTip.text: i18nd("dev.xarbit.appgrid",
            "Hidden apps stay out of the grid (right-click → Hide Application) and, by default, also out of search results. Turn this on to keep a hidden app findable by name without un-hiding it from the grid.")
        QQC2.ToolTip.visible: hovered
        QQC2.ToolTip.delay: Kirigami.Units.toolTipDelay
    }

    QQC2.CheckBox {
        id: showSearchShortcuts
        text: i18nd("dev.xarbit.appgrid", "Show the Alt+number badge on search results")
        checked: { void root.revision; return root.configuration.showSearchShortcuts }
        onToggled: root.configuration.showSearchShortcuts = checked
        QQC2.ToolTip.text: i18nd("dev.xarbit.appgrid",
            "Each of the first results gets an Alt+1..9 launch shortcut. Turn this off to hide the badges; the shortcuts still work.")
        QQC2.ToolTip.visible: hovered
        QQC2.ToolTip.delay: Kirigami.Units.toolTipDelay
    }

    // -- Plugins --
    // KDE's search is switched on and off with the features (General); here
    // only which of its plugins run, in KDE's own settings, as Kickoff has
    // it - shown while it is on.
    SectionTitle {
        text: i18ndc("dev.xarbit.appgrid", "@title:group", "Plugins")
        iconName: "plugins-symbolic"
    }
    // Off: where it went, not a gap (review 2026-12-20, UX S2).
    SettingNote {
        objectName: "searchPluginsOffNote"
        visible: !searchPlugins.visible
        text: i18nd("dev.xarbit.appgrid", "Search beyond apps is off, so the search finds apps only. You can turn it on under General.")
    }
    QQC2.Button {
        id: searchPlugins
        objectName: "searchPlugins"
        visible: { void root.revision; return root.configuration.useExtraRunners }
        text: i18nd("dev.xarbit.appgrid", "Configure Search Plugins…")
        icon.name: "settings-configure"
        onClicked: KCM.KCMLauncher.openSystemSettings("kcm_plasmasearch")
    }
}
