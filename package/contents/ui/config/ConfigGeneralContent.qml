/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Plasmoid-free body of the General settings page. The host (the daemon's
    ConfigWindow) injects the
    configuration object and the bits of context the page needs, then place
    this FormLayout inside their own scrollable page.

    Value-reading bindings depend on `revision` so a host can force a re-read
    of `configuration` after a revert / load-defaults — KConfigXT's read() /
    useDefaults() may not emit per-property NOTIFY signals.
*/

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts

import org.kde.kirigami as Kirigami
import org.kde.kquickcontrols as KQuickControls
import dev.xarbit.appgrid.models

import "../js/constants.js" as Const
import "../js/recentsrow.js" as RecentsRow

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
    property var availableShells: []    // string list of shell paths
    // () -> the categories, in order, as {name, icon, key}, for the start
    // category (AppGridController.categoryList); null: none offered (#222).
    property var categoryList: null
    property bool isUniversalBuild: false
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

    // Direct children of this one FormLayout (not a nested sub-form) so the
    // Icon: / Text label: rows share the page's label column and wide/wrap mode
    // with everything below them (#191).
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

    Item {
        visible: root.showWidgetSettings
        Kirigami.FormData.isSection: true
    }

    QQC2.SpinBox {
        id: gridColumns
        objectName: "gridColumns"
        Kirigami.FormData.label: i18nd("dev.xarbit.appgrid", "Icons per row:")
        from: root.ranges.gridColumns.min; to: root.ranges.gridColumns.max
        value: { void root.revision; return root.configuration.gridColumns }
        onValueModified: root.configuration.gridColumns = value
    }
    QQC2.SpinBox {
        id: gridRows
        objectName: "gridRows"
        Kirigami.FormData.label: i18nd("dev.xarbit.appgrid", "Visible rows:")
        from: root.ranges.gridRows.min; to: root.ranges.gridRows.max
        value: { void root.revision; return root.configuration.gridRows }
        onValueModified: root.configuration.gridRows = value
    }
    QQC2.ComboBox {
        id: iconSize
        Kirigami.FormData.label: i18nd("dev.xarbit.appgrid", "Size:")
        model: [i18nd("dev.xarbit.appgrid", "Small"), i18nd("dev.xarbit.appgrid", "Medium"), i18nd("dev.xarbit.appgrid", "Large")]
        currentIndex: { void root.revision; return root.configuration.iconSize }
        onActivated: root.configuration.iconSize = currentIndex
    }
    QQC2.Label {
        Layout.fillWidth: true
        Layout.maximumWidth: Kirigami.Units.gridUnit * 22
        wrapMode: Text.WordWrap
        font: Kirigami.Theme.smallFont
        opacity: 0.7
        text: i18nd("dev.xarbit.appgrid",
            "Drives icon size plus the surrounding content density: search field, category buttons, and search results scale together. Control buttons stay fixed.")
    }
    QQC2.ComboBox {
        id: categoryView
        objectName: "categoryView"
        Kirigami.FormData.label: i18nd("dev.xarbit.appgrid", "Show apps:")
        model: [i18ndc("dev.xarbit.appgrid", "@item:inlistbox how the apps show", "Flat"),
                i18ndc("dev.xarbit.appgrid", "@item:inlistbox how the apps show", "With Category Titles"),
                i18ndc("dev.xarbit.appgrid", "@item:inlistbox how the apps show", "In Category Folders")]
        currentIndex: { void root.revision; return root.configuration.categoryView }
        onActivated: root.configuration.categoryView = currentIndex
    }
    QQC2.ComboBox {
        id: sortMode
        objectName: "sortMode"
        Kirigami.FormData.label: i18nd("dev.xarbit.appgrid", "Sort order:")
        // The flat grid's: the category views follow the menu editor's order.
        enabled: categoryView.currentIndex === Const.CategoryView.Flat
        model: [i18nd("dev.xarbit.appgrid", "Alphabetical"), i18nd("dev.xarbit.appgrid", "Most Used")]
        currentIndex: { void root.revision; return root.configuration.sortMode }
        onActivated: root.configuration.sortMode = currentIndex
    }
    QQC2.ComboBox {
        id: categoryBarDisplay
        Kirigami.FormData.label: i18nd("dev.xarbit.appgrid", "Category tab style:")
        enabled: showCategoryBar.checked
        textRole: "text"
        valueRole: "value"
        // Values are stable enum ids (1 = legacy "Text only", folded into
        // Default now that the anchor tabs are always icon-only), so the
        // box maps by value rather than row index.
        model: [
            { value: 0, text: i18nd("dev.xarbit.appgrid", "Default") },
            { value: 2, text: i18nd("dev.xarbit.appgrid", "Icon and text") },
            { value: 3, text: i18nd("dev.xarbit.appgrid", "Icon only") },
        ]
        onActivated: root.configuration.categoryBarDisplay = currentValue
        // Install the currentIndex binding once the model is ready, so the
        // first evaluation can actually find the stored value (an inline
        // binding evaluates during creation before the model is assigned and
        // sticks at the fallback). Falls back to Default (0) for a value not
        // in the model — e.g. the dropped legacy "Text only" (1).
        Component.onCompleted: currentIndex = Qt.binding(function() {
            void root.revision
            return Math.max(0, indexOfValue(root.configuration.categoryBarDisplay))
        })
    }

    Item { Kirigami.FormData.isSection: true }

    QQC2.CheckBox {
        id: showCategoryBar
        Kirigami.FormData.label: i18nd("dev.xarbit.appgrid", "Behavior:")
        text: i18nd("dev.xarbit.appgrid", "Show category bar")
        checked: { void root.revision; return root.configuration.showCategoryBar }
        onToggled: root.configuration.showCategoryBar = checked
    }
    // The tab the launcher opens on (#222): All, the favourites, or one of the
    // categories of the mode chosen below - KDE's menu or AppGrid's own - as
    // they are now; a category only with the bar, the way back out of it.
    // Stored as startTab (0 All, 1 Favorites, 2 a category) and the category.
    // A category the mode does not have opens on All, and the box shows All.
    QQC2.ComboBox {
        id: startTab
        objectName: "startTab"
        Kirigami.FormData.label: i18nd("dev.xarbit.appgrid", "Start with:")
        // An id no category name can take (as CategoryBar's tabs).
        readonly property string favoritesValue: "\u0001favorites"
        readonly property bool favorites: currentValue === favoritesValue
        textRole: "text"
        valueRole: "value"
        // The tabs with the icons the category bar gives them.
        model: [{ value: "", text: i18nd("dev.xarbit.appgrid", "All applications"), icon: "applications-all-symbolic" },
                { value: favoritesValue, text: i18nd("dev.xarbit.appgrid", "Favorites"), icon: "bookmarks-symbolic" }].concat(
            (showCategoryBar.checked && root.categoryList ? root.categoryList() : [])
                // The key, not the shown name: a translated name lapsed when
                // the language changed (review 2026-12-13, Z1-DS).
                .map(category => ({ value: category.key, text: category.name, icon: category.icon })))
        // The two fixed tabs, then a line, then the categories.
        readonly property int firstCategoryRow: 2
        delegate: QQC2.ItemDelegate {
            id: startRow
            required property var modelData
            required property int index
            readonly property bool firstCategory: startRow.index === startTab.firstCategoryRow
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
        // Bound once the model is there, as categoryBarDisplay below.
        Component.onCompleted: currentIndex = Qt.binding(function() {
            void root.revision
            // The rows change with the bar and the category mode: follow
            // them, not only the stored choice (review 2026-12-13, F12-GLM).
            void model
            const tab = root.configuration.startTab
            return tab === 1 ? 1
                : tab === 2 ? Math.max(0, indexOfValue(root.configuration.startCategory)) : 0
        })
    }
    QQC2.CheckBox {
        id: sortFavoritesAlphabetically
        text: i18nd("dev.xarbit.appgrid", "Sort favorites alphabetically")
        checked: { void root.revision; return root.configuration.sortFavoritesAlphabetically }
        onToggled: root.configuration.sortFavoritesAlphabetically = checked
    }
    QQC2.CheckBox {
        id: enableActivities
        text: i18nd("dev.xarbit.appgrid", "Scope favorites and folders per activity")
        checked: { void root.revision; return root.configuration.enableActivities }
        onToggled: root.configuration.enableActivities = checked
    }
    QQC2.Label {
        Layout.fillWidth: true
        Layout.maximumWidth: Kirigami.Units.gridUnit * 22
        wrapMode: Text.WordWrap
        font: Kirigami.Theme.smallFont
        opacity: 0.7
        text: i18nd("dev.xarbit.appgrid",
            "Off keeps favorites and folders global. Turning it off later does not delete per-activity data, it just hides it until enabled again.")
    }
    QQC2.CheckBox {
        id: loadWebIcons
        text: i18nd("dev.xarbit.appgrid", "Load icons of web link favorites from their websites")
        checked: { void root.revision; return root.configuration.loadWebIcons }
        onToggled: root.configuration.loadWebIcons = checked
    }
    QQC2.Label {
        Layout.fillWidth: true
        Layout.maximumWidth: Kirigami.Units.gridUnit * 22
        wrapMode: Text.WordWrap
        font: Kirigami.Theme.smallFont
        opacity: 0.7
        text: i18nd("dev.xarbit.appgrid",
            "Asks each website for its icon and shows it on this computer. Off, web links show the browser icon and no website is contacted.")
    }
    QQC2.CheckBox {
        id: showRecentApps
        objectName: "showRecentApps"
        text: i18nd("dev.xarbit.appgrid", "Show recently used applications")
        // Where the row can show at all (RecentsRow.possible): the sort is
        // the flat grid's, so it does not grey this out for the category
        // views (review 2026-12-15, F11-SO).
        enabled: RecentsRow.possible({
            flat: categoryView.currentIndex === Const.CategoryView.Flat,
            folders: categoryView.currentIndex === Const.CategoryView.Folders,
            mostUsed: sortMode.currentIndex === AppFilterModel.MostUsed,
            startWithFavorites: startTab.favorites
        })
        checked: { void root.revision; return root.configuration.showRecentApps }
        onToggled: root.configuration.showRecentApps = checked
    }
    // 0 = as many as fit the row; more than fit and the row scrolls (#216).
    QQC2.SpinBox {
        id: recentAppsCount
        Kirigami.FormData.label: i18nd("dev.xarbit.appgrid", "Recently used shown:")
        enabled: showRecentApps.checked && showRecentApps.enabled
        from: root.ranges.recentAppsCount.min; to: root.ranges.recentAppsCount.max
        textFromValue: (value, locale) => value === 0
                       ? i18ndc("dev.xarbit.appgrid", "@item:inrange as many recent apps as fit the row", "Automatic")
                       : Number(value).toLocaleString(locale, "f", 0)
        valueFromText: (text, locale) => text === i18ndc("dev.xarbit.appgrid", "@item:inrange as many recent apps as fit the row", "Automatic")
                       ? 0 : Number.fromLocaleString(locale, text)
        value: { void root.revision; return root.configuration.recentAppsCount }
        onValueModified: root.configuration.recentAppsCount = value
    }
    QQC2.CheckBox {
        id: hideFavoritesFromRecents
        text: i18nd("dev.xarbit.appgrid", "Leave favorites out of recently used")
        enabled: showRecentApps.checked && showRecentApps.enabled
        checked: { void root.revision; return root.configuration.hideFavoritesFromRecents }
        onToggled: root.configuration.hideFavoritesFromRecents = checked
    }
    QQC2.CheckBox {
        id: hideEmptyCategories
        text: i18nd("dev.xarbit.appgrid", "Hide empty categories")
        enabled: showCategoryBar.checked
        checked: { void root.revision; return root.configuration.hideEmptyCategories }
        onToggled: root.configuration.hideEmptyCategories = checked
    }
    QQC2.CheckBox {
        id: openCategoryOnHover
        text: i18nd("dev.xarbit.appgrid", "Open categories on hover")
        enabled: showCategoryBar.checked
        checked: { void root.revision; return root.configuration.openCategoryOnHover }
        onToggled: root.configuration.openCategoryOnHover = checked
    }
    QQC2.ComboBox {
        id: openOnScreen
        objectName: "openOnScreen"
        visible: root.launcherWindowSettings
        Kirigami.FormData.label: i18nd("dev.xarbit.appgrid", "Open on:")
        // The rows in the order of the setting's values (#236).
        model: [
            i18ndc("dev.xarbit.appgrid", "@item:inlistbox open the launcher on", "Active screen"),
            i18ndc("dev.xarbit.appgrid", "@item:inlistbox open the launcher on", "Screen with the panel"),
            i18ndc("dev.xarbit.appgrid", "@item:inlistbox open the launcher on", "Primary screen")
        ]
        currentIndex: { void root.revision; return root.configuration.openOnScreen }
        onActivated: root.configuration.openOnScreen = currentIndex
    }

    Item {
        Kirigami.FormData.isSection: true
        visible: root.launcherWindowSettings
    }

    QQC2.Slider {
        id: verticalOffset
        objectName: "verticalOffset"
        visible: root.launcherWindowSettings
        Kirigami.FormData.label: i18nd("dev.xarbit.appgrid", "Vertical position:")
        from: root.ranges.verticalOffset.min; to: root.ranges.verticalOffset.max; stepSize: 25
        snapMode: QQC2.Slider.SnapAlways
        Layout.fillWidth: true
        Layout.minimumWidth: Kirigami.Units.gridUnit * 14
        value: { void root.revision; return root.configuration.verticalOffset }
        onMoved: root.configuration.verticalOffset = value
    }
    // One settings window serves every variant; these two place the launcher
    // window only (review 2026-12-13, F13-MI). Hidden altogether when a Panel
    // widget opened the settings.
    QQC2.Label {
        visible: root.launcherWindowSettings
        Layout.fillWidth: true
        Layout.maximumWidth: Kirigami.Units.gridUnit * 22
        text: i18nd("dev.xarbit.appgrid", "The screen and the position apply to the launcher window; the Panel widget's popup opens at its panel.")
        wrapMode: Text.Wrap
        font: Kirigami.Theme.smallFont
        opacity: 0.7
    }

    Item { Kirigami.FormData.isSection: true }

    QQC2.ComboBox {
        id: terminalShell
        objectName: "terminalShell"
        Kirigami.FormData.label: i18nd("dev.xarbit.appgrid", "Terminal shell:")
        Layout.fillWidth: true
        Layout.minimumWidth: Kirigami.Units.gridUnit * 14
        // The installed shells, and the stored one if it is not among them
        // (set by hand, or uninstalled): the box showed "Default" for it
        // while the launcher used it (review 2026-12-14 second round, F16-DS).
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

    Item {
        visible: root.isUniversalBuild === true
        Kirigami.FormData.isSection: true
    }

    QQC2.CheckBox {
        id: checkForUpdates
        visible: root.isUniversalBuild === true
        Kirigami.FormData.label: i18nd("dev.xarbit.appgrid", "Updates:")
        text: i18nd("dev.xarbit.appgrid", "Check the AppGrid website for new releases")
        checked: { void root.revision; return root.configuration.checkForUpdates }
        onToggled: root.configuration.checkForUpdates = checked
        QQC2.ToolTip.text: i18nd("dev.xarbit.appgrid", "Anonymous request once per day to %1. Shows an indicator near the session buttons when a new version is available; no automatic install.", "https://appgrid.xarbit.dev/api/latest.json")
        QQC2.ToolTip.visible: hovered
        QQC2.ToolTip.delay: Kirigami.Units.toolTipDelay
    }
}
