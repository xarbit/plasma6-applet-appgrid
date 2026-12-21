/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Plasmoid-free body of the General settings page: the panel button of the
    widget that opened the settings, the launcher window's place, what the
    launcher opens on, what it has at all, the shell commands run in and the
    way back to an earlier menu. The host (the daemon's ConfigWindow) injects the
    configuration object and the bits of context the page needs, then places
    this FormLayout inside its own scrollable page.

    Value-reading bindings depend on `revision` so a host can force a re-read
    of `configuration` after a revert / load-defaults — KConfigXT's read() /
    useDefaults() may not emit per-property NOTIFY signals.
*/

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts

import org.kde.kcmutils as KCM
import org.kde.kirigami as Kirigami
import org.kde.kquickcontrols as KQuickControls

import "../js/constants.js" as Const
import "../js/features.js" as FeatureRules

Kirigami.FormLayout {
    id: root

    // -- Injected context --------------------------------------------------
    property var configuration
    // Each setting's {min, max}, from the settings' definition (main.xml,
    // through SharedSettings::ranges): not spelt again here (review
    // 2026-12-15, F19-SO).
    required property var ranges
    property int formFactor: 0          // PlasmaCore.Types.FormFactor
    property int location: 0            // PlasmaCore.Types.Location (icon preview frame)
    // () -> the categories, in order, as {name, icon, key}, for the start
    // category (AppGridController.categoryList); null: none offered (#222).
    property var categoryList: null
    // The category sections have no All (Features.allApps): they show
    // every app already.
    readonly property bool sections: { void root.revision; return root.configuration.categoryView === Const.CategoryView.Titles }
    // The rule the launcher follows (js/features.js).
    readonly property var features: {
        void root.revision
        return { enableAllApps: root.configuration.enableAllApps, showCategoryBar: root.configuration.showCategoryBar,
                 sections: root.sections }
    }
    readonly property bool allAppsThere: FeatureRules.allApps(features)
    // A category can be the start tab (FeatureRules.categoryStart).
    readonly property bool categoriesOffered: FeatureRules.categoryStart(features)
    property bool isUniversalBuild: false
    property var availableShells: []    // string list of shell paths
    // The menu tree (MenuTreeModel), for "Restore an earlier menu…"; null
    // where the host has none - then it is not offered.
    property var menuTree: null
    property string defaultIcon: "dev.xarbit.appgrid"
    // The target widget's own settings - its panel button's icon and text label
    // (#191), its shortcut - live in that widget, not in `configuration`: the
    // settings window edits them on a separate object that round-trips to the
    // widget over D-Bus. Shown only when a widget opened the settings.
    property bool showWidgetSettings: true
    property var widgetConfiguration: configuration
    // (keySequence) -> its portable text, for the widget's shortcut; null: no
    // shortcut row.
    property var shortcutText: null
    // The settings only the launcher window honours (the screen it opens on,
    // its vertical position); off when a Panel widget opened the settings,
    // whose popup Plasma places. Not the grid's columns and rows: the popup
    // lays out the columns and sizes its body to the rows (#205).
    property bool launcherWindowSettings: true
    // Bumped by the host to force the value bindings below to re-read.
    property int revision: 0

    // -- Button & Launch --
    // Direct children of this one FormLayout (not a nested sub-form) so the
    // Icon: / Text label: rows share the page's label column and wide/wrap mode
    // with everything below them (#191).
    SectionTitle {
        visible: root.showWidgetSettings
        text: i18ndc("dev.xarbit.appgrid", "@title:group", "Button & Launch")
    }
    IconPickerButton {
        visible: root.showWidgetSettings
        Kirigami.FormData.label: i18nd("dev.xarbit.appgrid", "Icon:")
        configuration: root.widgetConfiguration
        location: root.location
        defaultIcon: root.defaultIcon
        revision: root.revision
    }

    LauncherLabelField {
        visible: root.showWidgetSettings
        Kirigami.FormData.label: i18nd("dev.xarbit.appgrid", "Text label:")
        configuration: root.widgetConfiguration
        formFactor: root.formFactor
        revision: root.revision
    }

    // The widget's own shortcut (Plasma's "Keyboard Shortcuts" page, which
    // "Configure AppGrid…" no longer opens). Meta alone is allowed, as there.
    KQuickControls.KeySequenceItem {
        id: widgetShortcut
        objectName: "widgetShortcut"
        visible: root.showWidgetSettings && root.shortcutText !== null
        Kirigami.FormData.label: i18nd("dev.xarbit.appgrid", "Shortcut:")
        patterns: KQuickControls.ShortcutPattern.Modifier | KQuickControls.ShortcutPattern.ModifierAndKey
        onKeySequenceModified: root.widgetConfiguration.globalShortcut = root.shortcutText(keySequence)
        // Set, not bound: its clear button assigns keySequence, which would
        // end a binding - a Reset or Cancel after that would show nothing.
        function load() { keySequence = root.widgetConfiguration.globalShortcut || "" }
        Component.onCompleted: load()
        Connections {
            target: root
            function onRevisionChanged() { widgetShortcut.load() }
        }
    }

    // -- Window & Position --
    // One settings window serves every variant; these place the launcher
    // window only (review 2026-12-13, F13-MI): hidden altogether when a
    // Panel widget opened the settings, whose popup Plasma places.
    SectionTitle {
        visible: root.launcherWindowSettings
        text: i18ndc("dev.xarbit.appgrid", "@title:group", "Window & Position")
    }
    QQC2.ComboBox {
        id: openOnScreen
        objectName: "openOnScreen"
        visible: root.launcherWindowSettings
        Kirigami.FormData.label: i18nd("dev.xarbit.appgrid", "Screen:")
        // The rows in the order of the setting's values (#236).
        model: [
            i18ndc("dev.xarbit.appgrid", "@item:inlistbox open the launcher on", "Active screen"),
            i18ndc("dev.xarbit.appgrid", "@item:inlistbox open the launcher on", "Screen with the panel"),
            i18ndc("dev.xarbit.appgrid", "@item:inlistbox open the launcher on", "Primary screen")
        ]
        currentIndex: { void root.revision; return root.configuration.openOnScreen }
        onActivated: root.configuration.openOnScreen = currentIndex
    }
    // The slider with its ends named: -100 the top, 0 the middle, 100 the
    // bottom of the free space.
    ColumnLayout {
        visible: root.launcherWindowSettings
        Kirigami.FormData.label: i18nd("dev.xarbit.appgrid", "Vertical position:")
        Layout.fillWidth: true
        Layout.minimumWidth: Kirigami.Units.gridUnit * 14
        spacing: 0
        QQC2.Slider {
            id: verticalOffset
            objectName: "verticalOffset"
            Layout.fillWidth: true
            from: root.ranges.verticalOffset.min; to: root.ranges.verticalOffset.max; stepSize: 25
            snapMode: QQC2.Slider.SnapAlways
            value: { void root.revision; return root.configuration.verticalOffset }
            onMoved: root.configuration.verticalOffset = value
        }
        // Anchored, not laid out in a row: with ends of different widths a
        // row put "Center" off the middle.
        Item {
            Layout.fillWidth: true
            implicitHeight: centerLabel.implicitHeight
            QQC2.Label {
                anchors.left: parent.left
                text: i18ndc("dev.xarbit.appgrid", "@label:slider the launcher's vertical position", "Top")
                font: Kirigami.Theme.smallFont
            }
            QQC2.Label {
                id: centerLabel
                anchors.horizontalCenter: parent.horizontalCenter
                text: i18ndc("dev.xarbit.appgrid", "@label:slider the launcher's vertical position", "Center")
                font: Kirigami.Theme.smallFont
            }
            QQC2.Label {
                anchors.right: parent.right
                text: i18ndc("dev.xarbit.appgrid", "@label:slider the launcher's vertical position", "Bottom")
                font: Kirigami.Theme.smallFont
            }
        }
    }

    // -- Startup --
    SectionTitle {
        text: i18ndc("dev.xarbit.appgrid", "@title:group", "Startup")
    }
    // The tab the launcher opens on (#222): All, the favourites, or one of the
    // menu's categories as they are now; a category only with the bar (the
    // Layout page's), the way back out of it.
    // Stored as startTab (0 All, 1 Favorites, 2 a category) and the category.
    // A category the mode does not have opens on All, and the box shows All.
    QQC2.ComboBox {
        id: startTab
        objectName: "startTab"
        Kirigami.FormData.label: i18nd("dev.xarbit.appgrid", "Open on tab:")
        // An id no category name can take (as CategoryBar's tabs).
        readonly property string favoritesValue: "\u0001favorites"
        readonly property bool favorites: currentValue === favoritesValue
        textRole: "text"
        valueRole: "value"
        // The tabs with the icons the category bar gives them.
        // All and the favourites only while they are there (General -
        // Features); without All the bar always shows, so its categories.
        readonly property var fixedRows: (root.allAppsThere
                ? [{ value: "", text: i18nd("dev.xarbit.appgrid", "All applications"), icon: "applications-all-symbolic" }] : []).concat(
            root.configuration.enableFavorites
                ? [{ value: favoritesValue, text: i18nd("dev.xarbit.appgrid", "Favorites"), icon: "bookmarks-symbolic" }] : [])
        model: fixedRows.concat(
            (root.categoriesOffered && root.categoryList ? root.categoryList() : [])
                // The key, not the shown name: a translated name lapsed when
                // the language changed (review 2026-12-13, Z1-DS).
                .map(category => ({ value: category.key, text: category.name, icon: category.icon })))
        // The fixed tabs, then a line, then the categories.
        readonly property int firstCategoryRow: fixedRows.length
        delegate: QQC2.ItemDelegate {
            id: startRow
            required property var modelData
            required property int index
            // A line under the fixed rows - none above the first row.
            readonly property bool firstCategory: startRow.index === startTab.firstCategoryRow && startTab.firstCategoryRow > 0
            width: ListView.view ? ListView.view.width : implicitWidth
            text: startRow.modelData.text
            icon.name: startRow.modelData.icon
            highlighted: startTab.highlightedIndex === startRow.index
            topPadding: startRow.firstCategory ? separator.height + Kirigami.Units.smallSpacing * 2 : undefined
            Kirigami.Separator {
                id: separator
                visible: startRow.firstCategory
                anchors { left: parent.left; right: parent.right; top: parent.top; topMargin: Kirigami.Units.smallSpacing }
            }
        }
        // The choice is read before writing: each write re-runs the
        // currentIndex binding below, which moves currentValue (and
        // favorites) back to what is stored until both are written - the
        // second write then wrote that old choice, and a category picked
        // after Favorites came out as All.
        onActivated: {
            const value = currentValue
            const tab = value === favoritesValue ? 1 : value === "" ? 0 : 2
            root.configuration.startCategory = tab === 2 ? value : ""
            root.configuration.startTab = tab
        }
        // Bound once the model is there: inline, the first evaluation ran
        // before it and stuck at All.
        Component.onCompleted: currentIndex = Qt.binding(function() {
            void root.revision
            // The rows change with the bar and the category mode: follow
            // them, not only the stored choice (review 2026-12-13, F12-GLM).
            void model
            const tab = root.configuration.startTab
            const row = indexOfValue(tab === 1 ? favoritesValue : tab === 2 ? root.configuration.startCategory : "")
            // Not there: All, or without it the first category - where the
            // launcher opens then (ViewState).
            return row >= 0 ? row : root.allAppsThere ? 0 : Math.min(firstCategoryRow, count - 1)
        })
    }
    SettingNote {
        objectName: "startCategoryHint"
        visible: !root.categoriesOffered
        text: i18nd("dev.xarbit.appgrid", "A category can be the first tab only with the category bar: turn it on under Layout → Grid View.")
    }
    QQC2.CheckBox {
        id: hideGridWhenEmpty
        objectName: "hideGridWhenEmpty"
        visible: root.launcherWindowSettings
        Kirigami.FormData.label: i18nd("dev.xarbit.appgrid", "Compact mode:")
        text: i18nd("dev.xarbit.appgrid", "Hide app grid until I start typing")
        checked: { void root.revision; return root.configuration.hideGridWhenEmpty }
        onToggled: root.configuration.hideGridWhenEmpty = checked
        QQC2.ToolTip.text: i18nd("dev.xarbit.appgrid", "Press the Down arrow key to show the grid without typing.")
        QQC2.ToolTip.visible: hovered
        QQC2.ToolTip.delay: Kirigami.Units.toolTipDelay
    }
    // Its other way in, whichever launcher the settings are for: the key of
    // "Open in Compact Mode" (dev.xarbit.appgrid.kglobalaccel.desktop). The
    // KCM takes no argument, so the note says what to look for.
    QQC2.Button {
        objectName: "compactShortcut"
        Kirigami.FormData.label: i18nd("dev.xarbit.appgrid", "Compact mode shortcut:")
        text: i18ndc("dev.xarbit.appgrid", "@action:button", "Configure Shortcuts…")
        icon.name: "configure-shortcuts"
        Accessible.description: compactShortcutNote.text
        onClicked: KCM.KCMLauncher.openSystemSettings("kcm_keys")
    }
    SettingNote {
        id: compactShortcutNote
        text: i18nd("dev.xarbit.appgrid", "AppGrid can also open as just a search bar with a shortcut of its own, however it opens otherwise. Look for AppGrid on the Shortcuts page and set a key for Open in Compact Mode.")
    }

    // -- Core features --
    // What the launcher has at all: off, a feature is gone - its menu
    // entries and settings hidden, nothing of it loaded (owner, 2026-12-20).
    // Each says what it is, what it does and what goes without it, and names
    // the KDE technology behind it in brackets, if any (owner, 2026-12-21).
    // The
    // switches are read in one place: AppGridController::setConfig, and
    // js/features.js for what follows from them.
    SectionTitle {
        text: i18ndc("dev.xarbit.appgrid", "@title:group", "Enable/Disable Core Features")
    }
    SettingNote {
        text: i18nd("dev.xarbit.appgrid", "Turn off anything you don't need. AppGrid then doesn't load it.")
    }
    // The tabs.
    QQC2.CheckBox {
        id: enableAllApps
        objectName: "enableAllApps"
        // Read with it by a screen reader (review 2026-12-20, UX N5).
        Accessible.description: enableAllAppsDescription.text
        text: i18nd("dev.xarbit.appgrid", "All applications tab")
        // Not with the category sections: they have no All tab.
        enabled: !root.sections
        checked: { void root.revision; return root.configuration.enableAllApps }
        onToggled: root.configuration.enableAllApps = checked
    }
    SettingNote {
        id: enableAllAppsDescription
        objectName: "enableAllAppsDescription"
        text: root.sections
            ? i18nd("dev.xarbit.appgrid", "The category sections already list every app, so they have no All applications tab. To use it, pick another arrangement under Layout.")
            : i18nd("dev.xarbit.appgrid", "A tab with every app you have installed. When off, AppGrid opens on a category and always shows the category bar, and recently used apps move to Favorites. Search still finds all your apps.")
    }
    QQC2.CheckBox {
        id: enableFavorites
        objectName: "enableFavorites"
        // Read with it by a screen reader (review 2026-12-20, UX N5).
        Accessible.description: enableFavoritesDescription.text
        text: i18nd("dev.xarbit.appgrid", "Favorites (KActivities)")
        checked: { void root.revision; return root.configuration.enableFavorites }
        onToggled: root.configuration.enableFavorites = checked
    }
    SettingNote {
        id: enableFavoritesDescription
        objectName: "enableFavoritesDescription"
        text: i18nd("dev.xarbit.appgrid", "Keep the apps, files and links you use most in one place. It is the same list Kickoff uses. When off, the Favorites tab and all favorite options disappear. Your favorites are not deleted.")
    }
    // The search.
    // KDE's search (KRunner's plugins): its key stays useExtraRunners, as
    // the Search page had it. Off, no runner is loaded at all.
    QQC2.CheckBox {
        id: useExtraRunners
        objectName: "useExtraRunners"
        // Read with it by a screen reader (review 2026-12-20, UX N5).
        Accessible.description: useExtraRunnersDescription.text
        text: i18nd("dev.xarbit.appgrid", "Search beyond apps (KDE Search/KRunner)")
        checked: { void root.revision; return root.configuration.useExtraRunners }
        onToggled: root.configuration.useExtraRunners = checked
    }
    SettingNote {
        id: useExtraRunnersDescription
        objectName: "useExtraRunnersDescription"
        text: i18nd("dev.xarbit.appgrid", "Search also finds files, settings, calculations, web shortcuts and more, using the same plugins as KRunner. You can choose them on the Search page. When off, search only finds apps.")
    }
    QQC2.CheckBox {
        id: enableSearchCommands
        objectName: "enableSearchCommands"
        // Read with it by a screen reader (review 2026-12-20, UX N5).
        Accessible.description: enableSearchCommandsDescription.text
        text: i18nd("dev.xarbit.appgrid", "Search commands (KIO)")
        checked: { void root.revision; return root.configuration.enableSearchCommands }
        onToggled: root.configuration.enableSearchCommands = checked
    }
    SettingNote {
        id: enableSearchCommandsDescription
        objectName: "enableSearchCommandsDescription"
        text: i18nd("dev.xarbit.appgrid", "Type t: to run a command in a terminal, : to run it directly, / to browse your files, or ? to see all commands. When off, everything you type is searched.")
    }
    // What AppGrid learns from use.
    QQC2.CheckBox {
        id: enableUsageHistory
        objectName: "enableUsageHistory"
        // Read with it by a screen reader (review 2026-12-20, UX N5).
        Accessible.description: enableUsageHistoryDescription.text
        text: i18nd("dev.xarbit.appgrid", "Learn from app usage (KActivities Stats)")
        checked: { void root.revision; return root.configuration.enableUsageHistory }
        onToggled: root.configuration.enableUsageHistory = checked
    }
    SettingNote {
        id: enableUsageHistoryDescription
        objectName: "enableUsageHistoryDescription"
        text: i18nd("dev.xarbit.appgrid", "Shows a row of recently used apps, offers the Most Used sort order and lists the apps you use often first in search. When off, AppGrid stops recording which apps you open.")
    }
    // The recents need All or the favourites (js/features.js): said where
    // they go (review 2026-12-20, UX S4).
    SettingNote {
        objectName: "noRecentsNote"
        visible: { void root.revision; return root.configuration.enableUsageHistory && !root.configuration.enableFavorites && !root.allAppsThere }
        text: i18nd("dev.xarbit.appgrid", "Without the All applications tab and Favorites, there is no row of recently used apps.")
    }
    // Its key stays showNewAppBadge, as the Appearance page had it.
    QQC2.CheckBox {
        id: showNewAppBadge
        objectName: "showNewAppBadge"
        // Read with it by a screen reader (review 2026-12-20, UX N5).
        Accessible.description: showNewAppBadgeDescription.text
        text: i18nd("dev.xarbit.appgrid", "New app badges")
        checked: { void root.revision; return root.configuration.showNewAppBadge }
        onToggled: root.configuration.showNewAppBadge = checked
    }
    SettingNote {
        id: showNewAppBadgeDescription
        objectName: "showNewAppBadgeDescription"
        text: i18nd("dev.xarbit.appgrid", "Marks apps you installed in the last few days until you first open them. When off, nothing is marked, and apps installed in the meantime are not marked later.")
    }
    // The system.
    QQC2.CheckBox {
        id: enableDiscover
        objectName: "enableDiscover"
        // Read with it by a screen reader (review 2026-12-20, UX N5).
        Accessible.description: enableDiscoverDescription.text
        text: i18nd("dev.xarbit.appgrid", "Software management (Discover)")
        checked: { void root.revision; return root.configuration.enableDiscover }
        onToggled: root.configuration.enableDiscover = checked
    }
    SettingNote {
        id: enableDiscoverDescription
        objectName: "enableDiscoverDescription"
        text: i18nd("dev.xarbit.appgrid", "Adds \"Manage in Discover…\" to the menu of the apps Discover can manage, so you can update or uninstall them. When off, the option is gone.")
    }
    // Edit the KDE menu's categories in AppGrid (docs/menu-editing.md): in
    // every arrangement, each offering what it shows. Off by default.
    QQC2.CheckBox {
        id: arrangeSystemCategories
        objectName: "arrangeSystemCategories"
        // Read with it by a screen reader (review 2026-12-20, UX N5).
        Accessible.description: arrangeSystemCategoriesDescription.text
        text: i18nd("dev.xarbit.appgrid", "Edit the application menu (KMenuEdit)")
        checked: { void root.revision; return root.configuration.arrangeSystemCategories }
        onToggled: root.configuration.arrangeSystemCategories = checked
    }
    // Always shown: what it changes reaches beyond AppGrid.
    SettingNote {
        id: arrangeSystemCategoriesDescription
        objectName: "arrangeSystemCategoriesDescription"
        text: i18nd("dev.xarbit.appgrid", "Move, rename and group the application menu's categories in AppGrid. Kickoff, Kicker and the Menu Editor show the changes too; Restore an Earlier Menu at the end of this page undoes them. When off, AppGrid shows the menu as it is.")
    }

    // -- Updates --
    SectionTitle {
        visible: root.isUniversalBuild === true
        text: i18ndc("dev.xarbit.appgrid", "@title:group", "Updates")
    }

    QQC2.CheckBox {
        id: checkForUpdates
        visible: root.isUniversalBuild === true
        text: i18nd("dev.xarbit.appgrid", "Check the AppGrid website for new releases")
        checked: { void root.revision; return root.configuration.checkForUpdates }
        onToggled: root.configuration.checkForUpdates = checked
        QQC2.ToolTip.text: i18nd("dev.xarbit.appgrid", "Anonymous request once per day to %1. Shows an indicator near the session buttons when a new version is available; no automatic install.", "https://appgrid.xarbit.dev/api/latest.json")
        QQC2.ToolTip.visible: hovered
        QQC2.ToolTip.delay: Kirigami.Units.toolTipDelay
    }

    // -- Commands --

    SectionTitle {
        text: i18ndc("dev.xarbit.appgrid", "@title:group", "Commands")
    }
    // The shell the t: and : commands and the header actions run in. The installed shells, and the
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
    SettingNote {
        objectName: "terminalShellNote"
        text: { void root.revision; return root.configuration.enableSearchCommands
            ? i18nd("dev.xarbit.appgrid", "Runs what you type after t: (in a terminal) or : (directly), and your own header actions.")
            : i18nd("dev.xarbit.appgrid", "Runs your own header actions.") }
    }

    // -- Application menu --
    SectionTitle {
        visible: !!root.menuTree
        text: i18ndc("dev.xarbit.appgrid", "@title:group", "Application Menu")
    }
    // The menu as it was before a change: offered while there is one, with
    // the setting on or off - turned off, it is still the way back.
    QQC2.Button {
        id: restoreMenu
        objectName: "restoreMenu"
        visible: !!root.menuTree
        text: i18ndc("dev.xarbit.appgrid", "@action:button", "Restore an Earlier Menu…")
        icon.name: "edit-undo-history"
        onClicked: menuStates.open()
    }
    MenuStatesDialog {
        id: menuStates
        objectName: "menuStates"
        menuTree: root.menuTree
    }
}
