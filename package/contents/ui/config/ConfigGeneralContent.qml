/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Plasmoid-free body of the General settings page: the panel button of the
    widget that opened the settings, the launcher window's place, and what
    the launcher opens on. The host (the daemon's ConfigWindow) injects the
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

    // -- Panel Button --
    // Direct children of this one FormLayout (not a nested sub-form) so the
    // Icon: / Text label: rows share the page's label column and wide/wrap mode
    // with everything below them (#191).
    Item {
        visible: root.showWidgetSettings
        Kirigami.FormData.isSection: true
        Kirigami.FormData.label: i18ndc("dev.xarbit.appgrid", "@title:group", "Panel Button")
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

    // -- Window --
    // One settings window serves every variant; these place the launcher
    // window only (review 2026-12-13, F13-MI): hidden altogether when a
    // Panel widget opened the settings, whose popup Plasma places.
    Item {
        visible: root.launcherWindowSettings
        Kirigami.FormData.isSection: true
        Kirigami.FormData.label: i18ndc("dev.xarbit.appgrid", "@title:group", "Window")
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

    // -- Features --
    // What the launcher has at all: off, a feature is gone - its menu
    // entries and settings hidden, nothing of it loaded (owner, 2026-12-20).
    // The switches are read in one place: AppGridController::setConfig.
    Item {
        Kirigami.FormData.isSection: true
        Kirigami.FormData.label: i18ndc("dev.xarbit.appgrid", "@title:group", "Features")
    }
    QQC2.CheckBox {
        id: enableAllApps
        objectName: "enableAllApps"
        text: i18nd("dev.xarbit.appgrid", "All applications")
        // Not with the category sections: they have no All tab.
        enabled: !root.sections
        checked: { void root.revision; return root.configuration.enableAllApps }
        onToggled: root.configuration.enableAllApps = checked
        QQC2.ToolTip.text: i18nd("dev.xarbit.appgrid", "Off, there is no tab with every app: the categories are the tabs, and the search still finds every app.")
        QQC2.ToolTip.visible: hovered
        QQC2.ToolTip.delay: Kirigami.Units.toolTipDelay
    }
    SettingNote {
        objectName: "allAppsSectionsHint"
        visible: root.sections
        text: i18nd("dev.xarbit.appgrid", "The category sections show every app already: they have no All applications tab, and the recently used apps show with the favorites.")
    }
    QQC2.CheckBox {
        id: enableUsageHistory
        objectName: "enableUsageHistory"
        text: i18nd("dev.xarbit.appgrid", "Usage history")
        checked: { void root.revision; return root.configuration.enableUsageHistory }
        onToggled: root.configuration.enableUsageHistory = checked
        QQC2.ToolTip.text: i18nd("dev.xarbit.appgrid", "Off, AppGrid does not read which apps you used: no recently used row, no Most Used sort, no ranking by use. What KDE keeps is left as it is.")
        QQC2.ToolTip.visible: hovered
        QQC2.ToolTip.delay: Kirigami.Units.toolTipDelay
    }
    QQC2.CheckBox {
        id: enableFavorites
        objectName: "enableFavorites"
        text: i18nd("dev.xarbit.appgrid", "Favorites")
        checked: { void root.revision; return root.configuration.enableFavorites }
        onToggled: root.configuration.enableFavorites = checked
        QQC2.ToolTip.text: i18nd("dev.xarbit.appgrid", "Off, the favorites are nowhere: no tab, no menu entries, not in the search. They are kept, and back when this is turned on.")
        QQC2.ToolTip.visible: hovered
        QQC2.ToolTip.delay: Kirigami.Units.toolTipDelay
    }
    // KDE's search (KRunner's plugins): its key stays useExtraRunners, as
    // the Search page had it. Off, no runner is loaded at all.
    QQC2.CheckBox {
        id: useExtraRunners
        objectName: "useExtraRunners"
        text: i18nd("dev.xarbit.appgrid", "KDE search results (files, calculator, settings…)")
        checked: { void root.revision; return root.configuration.useExtraRunners }
        onToggled: root.configuration.useExtraRunners = checked
        QQC2.ToolTip.text: i18nd("dev.xarbit.appgrid", "KDE's search plugins, as KRunner runs them: the calculator, unit conversion, files, bookmarks, web shortcuts. Which of them run is chosen under Search.")
        QQC2.ToolTip.visible: hovered
        QQC2.ToolTip.delay: Kirigami.Units.toolTipDelay
    }
    QQC2.CheckBox {
        id: enableDiscover
        objectName: "enableDiscover"
        text: i18nd("dev.xarbit.appgrid", "Manage apps in Discover")
        checked: { void root.revision; return root.configuration.enableDiscover }
        onToggled: root.configuration.enableDiscover = checked
    }

    // -- Opening --
    Item {
        Kirigami.FormData.isSection: true
        Kirigami.FormData.label: i18ndc("dev.xarbit.appgrid", "@title:group", "Opening")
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
        text: i18nd("dev.xarbit.appgrid", "A category can be the first tab only with the category bar: turn it on under Layout → Categories.")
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

    // -- Updates --
    Item {
        visible: root.isUniversalBuild === true
        Kirigami.FormData.isSection: true
        Kirigami.FormData.label: i18ndc("dev.xarbit.appgrid", "@title:group", "Updates")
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
}
