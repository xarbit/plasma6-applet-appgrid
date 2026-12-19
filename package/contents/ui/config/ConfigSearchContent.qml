/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Plasmoid-free body of the Search settings page: the search field, the
    results, KDE's search plugins and the shell commands run in. Hosts inject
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
    property var availableShells: []    // string list of shell paths
    property int revision: 0

    // -- Search --

    Item {
        Kirigami.FormData.isSection: true
        Kirigami.FormData.label: i18ndc("dev.xarbit.appgrid", "@title:group", "Search")
    }
    QQC2.CheckBox {
        id: searchAll
        text: i18nd("dev.xarbit.appgrid", "Search all apps regardless of active tab")
        checked: { void root.revision; return root.configuration.searchAll }
        onToggled: root.configuration.searchAll = checked
    }

    // The text the empty search field shows (#212); empty keeps the default,
    // which the field shows as its own placeholder.
    Kirigami.ActionTextField {
        id: searchPlaceholder
        Kirigami.FormData.label: i18nd("dev.xarbit.appgrid", "Placeholder text:")
        Layout.fillWidth: true
        Layout.minimumWidth: Kirigami.Units.gridUnit * 14
        placeholderText: i18nd("dev.xarbit.appgrid", "Search apps or type ? for commands")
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

    Item {
        Kirigami.FormData.isSection: true
        Kirigami.FormData.label: i18ndc("dev.xarbit.appgrid", "@title:group", "Results")
    }
    QQC2.CheckBox {
        id: searchUsesFrecency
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

    Item {
        Kirigami.FormData.isSection: true
        Kirigami.FormData.label: i18ndc("dev.xarbit.appgrid", "@title:group", "Plugins")
    }
    QQC2.CheckBox {
        id: useExtraRunners
        text: i18nd("dev.xarbit.appgrid", "Use KDE search plugins (KRunner)")
        checked: { void root.revision; return root.configuration.useExtraRunners }
        onToggled: root.configuration.useExtraRunners = checked
        QQC2.ToolTip.text: i18nd("dev.xarbit.appgrid", "Includes the calculator, unit conversion, file search, bookmarks, web shortcuts and other KRunner plugins. Use \"Configure Search Plugins\" to choose which are active.")
        QQC2.ToolTip.visible: hovered
        QQC2.ToolTip.delay: Kirigami.Units.toolTipDelay
    }

    QQC2.Button {
        text: i18nd("dev.xarbit.appgrid", "Configure Search Plugins…")
        icon.name: "settings-configure"
        enabled: useExtraRunners.checked
        onClicked: KCM.KCMLauncher.openSystemSettings("kcm_plasmasearch")
    }
    DisabledHint {
        objectName: "searchPluginsHint"
        visible: !useExtraRunners.checked
        text: i18nd("dev.xarbit.appgrid", "Needs the plugins: turn on Use KDE search plugins above.")
    }

    // -- Commands --

    Item {
        Kirigami.FormData.isSection: true
        Kirigami.FormData.label: i18ndc("dev.xarbit.appgrid", "@title:group", "Commands")
    }
    // The shell the ! prefix's commands run in. The installed shells, and the
    // stored one if it is not among them (set by hand, or uninstalled): the
    // box showed "Default" for it while the launcher used it (review
    // 2026-12-14 second round, F16-DS).
    QQC2.ComboBox {
        id: terminalShell
        objectName: "terminalShell"
        Kirigami.FormData.label: i18nd("dev.xarbit.appgrid", "Shell for commands:")
        Layout.fillWidth: true
        Layout.minimumWidth: Kirigami.Units.gridUnit * 14
        readonly property var shells: {
            const installed = root.availableShells || []
            const stored = root.configuration.terminalShell
            return stored && installed.indexOf(stored) < 0 ? installed.concat([stored]) : installed
        }
        model: [i18nd("dev.xarbit.appgrid", "Default (/bin/sh)")].concat(shells)
        currentIndex: {
            void root.revision // re-read trigger
            return shells.indexOf(root.configuration.terminalShell) + 1
        }
        onActivated: function(index) {
            root.configuration.terminalShell = index === 0 ? "" : shells[index - 1] || ""
        }
    }
    QQC2.Label {
        Layout.fillWidth: true
        Layout.maximumWidth: Kirigami.Units.gridUnit * 22
        wrapMode: Text.WordWrap
        font: Kirigami.Theme.smallFont
        opacity: 0.7
        text: i18nd("dev.xarbit.appgrid", "Runs what you type after t: (in a terminal) or : (directly), and your own header actions.")
    }
}
