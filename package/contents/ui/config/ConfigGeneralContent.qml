/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Plasmoid-free body of the General settings page: the panel button of the
    widget that opened the settings, the launcher window's place, what the
    launcher opens on, what it has at all, the shell commands run in and the
    way back to an earlier menu. The host (the daemon's ConfigWindow) injects the
    configuration object and the bits of context the page needs, then places
    it inside its own scrollable page.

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
import "../js/richtext.js" as RichText

PageColumn {
    id: root

    // -- Injected context --------------------------------------------------
    property var configuration
    // Each setting's {min, max}, from the settings' definition (main.xml,
    // through SharedSettings::ranges): not spelt again here (review
    // 2026-12-15, F19-SO).
    required property var ranges
    property int formFactor: 0          // PlasmaCore.Types.FormFactor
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
    // The widget that opened the settings: its button as it is on the
    // panel, and what it opens with.
    SectionTitle {
        visible: root.showWidgetSettings
        text: i18ndc("dev.xarbit.appgrid", "@title:group", "Button & Launch")
        iconName: "start-here-symbolic"
    }
    RowLayout {
        visible: root.showWidgetSettings
        Layout.fillWidth: true
        spacing: Kirigami.Units.gridUnit

        Rectangle {
            objectName: "buttonPicture"
            Layout.alignment: Qt.AlignVCenter
            implicitWidth: Math.min(buttonRow.implicitWidth + Kirigami.Units.gridUnit * 2, Kirigami.Units.gridUnit * 11)
            implicitHeight: Kirigami.Units.iconSizes.large + Kirigami.Units.largeSpacing
            radius: Kirigami.Units.cornerRadius
            color: Qt.tint(Kirigami.Theme.backgroundColor, Qt.alpha(Kirigami.Theme.textColor, 0.08))
            border.width: 1
            border.color: iconPicker.dropHovered ? Kirigami.Theme.highlightColor : Qt.alpha(Kirigami.Theme.textColor, 0.25)
            // An image dropped here, as on the button that chooses one.
            IconDropArea {
                anchors.fill: parent
                picker: iconPicker
            }
            RowLayout {
                id: buttonRow
                anchors.centerIn: parent
                width: Math.min(implicitWidth, parent.width - Kirigami.Units.gridUnit)
                spacing: Kirigami.Units.largeSpacing
                Kirigami.Icon {
                    implicitWidth: Kirigami.Units.iconSizes.medium
                    implicitHeight: implicitWidth
                    source: iconPicker.iconText
                }
                QQC2.Label {
                    objectName: "buttonPictureLabel"
                    Layout.fillWidth: true
                    visible: text.length > 0 && launcherLabel.enabled
                    text: launcherLabel.text
                    textFormat: Text.PlainText
                    elide: Text.ElideRight
                    Accessible.ignored: true
                }
            }
        }
        Kirigami.FormLayout {
            Layout.fillWidth: true
            IconPickerButton {
                id: iconPicker
                Kirigami.FormData.label: i18nd("dev.xarbit.appgrid", "Icon:")
                configuration: root.widgetConfiguration
                defaultIcon: root.defaultIcon
                revision: root.revision
            }
            LauncherLabelField {
                id: launcherLabel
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
        }
    }

    // -- Window & Position --
    // One settings window serves every variant; these place the launcher
    // window only (review 2026-12-13, F13-MI): hidden altogether when a
    // Panel widget opened the settings, whose popup Plasma places.
    SectionTitle {
        visible: root.launcherWindowSettings
        text: i18ndc("dev.xarbit.appgrid", "@title:group", "Window & Position")
        iconName: "preferences-system-windows-move-symbolic"
    }
    RowLayout {
        visible: root.launcherWindowSettings
        Layout.fillWidth: true
        spacing: Kirigami.Units.gridUnit
        ScreenPicture {
            objectName: "positionPicture"
            screenWidth: Kirigami.Units.gridUnit * 11
            position: { void root.revision; return root.configuration.verticalOffset }
        }
        Kirigami.FormLayout {
            Layout.fillWidth: true
            QQC2.ComboBox {
                id: openOnScreen
                objectName: "openOnScreen"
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
        }
    }

    // -- Startup --
    SectionTitle {
        text: i18ndc("dev.xarbit.appgrid", "@title:group", "Startup")
        iconName: "system-run-symbolic"
    }
    // Compact mode, as it looks.
    RowLayout {
        objectName: "hideGridWhenEmpty"
        visible: root.launcherWindowSettings
        readonly property bool compact: { void root.revision; return root.configuration.hideGridWhenEmpty }
        id: openAs
        Layout.fillWidth: true
        spacing: Kirigami.Units.largeSpacing
        Accessible.role: Accessible.Grouping
        Accessible.name: i18ndc("dev.xarbit.appgrid", "@title:group the ways the launcher can open", "How AppGrid opens")
        Repeater {
            model: [i18ndc("dev.xarbit.appgrid", "@option:radio how the launcher opens", "With the app grid"),
                    i18ndc("dev.xarbit.appgrid", "@option:radio how the launcher opens", "As a search bar, until I type")]
            delegate: PictureChoice {
                id: way
                required property int index
                required property string modelData
                objectName: "openAs" + index
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.preferredWidth: 1
                text: modelData
                chosen: openAs.compact === (index === 1)
                onPicked: root.configuration.hideGridWhenEmpty = index === 1
                picture: ScreenPicture {
                    searchBarOnly: way.index === 1
                    position: { void root.revision; return root.configuration.verticalOffset }
                }
            }
        }
    }
    Kirigami.FormLayout {
        id: startupForm
        Layout.fillWidth: true
        Layout.topMargin: Kirigami.Units.largeSpacing
        SettingNote {
            visible: root.launcherWindowSettings && openAs.compact
            text: i18nd("dev.xarbit.appgrid", "Press the Down arrow key to show the grid without typing.")
        }
        // The tab the launcher opens on (#222): All, the favourites, or one of the
        // menu's categories as they are now; a category only with the bar (the
        // Appearance page's), the way back out of it.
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
                objectName: "startTabRow"
                required property var modelData
                required property int index
                // A line under the fixed rows - none above the first row.
                readonly property bool firstCategory: startRow.index === startTab.firstCategoryRow && startTab.firstCategoryRow > 0
                width: ListView.view ? ListView.view.width : implicitWidth
                // A category's name, from a .directory file: as typed, never
                // markup - a button's text reads it (review 2026-12-27, F1-4-DS).
                text: RichText.neutralize(startRow.modelData.text)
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
            text: i18nd("dev.xarbit.appgrid", "A category can be the first tab only with the category bar: turn it on under Appearance → Placement.")
        }
        // Its other way in, whichever launcher the settings are for: the key of
        // "Open in Compact Mode" (dev.xarbit.appgrid.kglobalaccel.desktop). The
        // KCM takes no argument, so the note says what to look for.
        QQC2.Button {
            objectName: "compactShortcut"
            Kirigami.FormData.label: i18nd("dev.xarbit.appgrid", "Search bar shortcut:")
            text: i18ndc("dev.xarbit.appgrid", "@action:button", "Configure Shortcuts…")
            icon.name: "configure-shortcuts"
            Accessible.description: compactShortcutNote.text
            onClicked: KCM.KCMLauncher.openSystemSettings("kcm_keys")
        }
        SettingNote {
            id: compactShortcutNote
            text: i18nd("dev.xarbit.appgrid", "Opens AppGrid as a search bar, however it opens otherwise. Look for AppGrid on the Shortcuts page and set a key for Open in Compact Mode.")
        }
        // daemonAtLogin: the launcher kept in memory from login (the
        // autostart entry, LoginStart). A Panel widget's launcher is its own
        // popup and needs none.
        QQC2.ComboBox {
            objectName: "daemonAtLogin"
            Kirigami.FormData.label: i18nd("dev.xarbit.appgrid", "Ready at login:")
            // The rows in the order of the setting's values.
            model: [
                i18ndc("dev.xarbit.appgrid", "@item:inlistbox keep the launcher ready at login", "When a Launcher widget is set up"),
                i18ndc("dev.xarbit.appgrid", "@item:inlistbox keep the launcher ready at login", "Always"),
                i18ndc("dev.xarbit.appgrid", "@item:inlistbox keep the launcher ready at login", "Never")
            ]
            currentIndex: { void root.revision; return root.configuration.daemonAtLogin }
            onActivated: index => root.configuration.daemonAtLogin = index
            Accessible.description: daemonAtLoginNote.text
        }
        SettingNote {
            id: daemonAtLoginNote
            text: i18nd("dev.xarbit.appgrid", "Keeps the launcher in memory from login, so it opens at once. Without it, the first opening takes a moment.")
        }
    }

    // -- Features --
    // What the launcher has at all: off, a feature is gone - its menu
    // entries and settings hidden, nothing of it loaded (owner, 2026-12-20).
    // Each says what it does and names the KDE technology behind it, if any
    // (owner, 2026-12-21). The switches are read in one place:
    // AppGridController::setConfig, and js/features.js for what follows
    // from them.
    SectionTitle {
        text: i18ndc("dev.xarbit.appgrid", "@title:group", "Optional Features")
        iconName: "preferences-plugin-symbolic"
    }
    SettingNote {
        Layout.maximumWidth: -1
        text: i18nd("dev.xarbit.appgrid", "Turn off anything you don't need. AppGrid then doesn't load it.")
    }
    ListFrame {
        Layout.fillWidth: true
        FeatureSwitch {
            configuration: root.configuration
            revision: root.revision
            key: "enableAllApps"
            name: i18nd("dev.xarbit.appgrid", "All applications tab")
            iconName: "view-app-grid-symbolic"
            // Not with the category sections: they have no All tab.
            switchEnabled: !root.sections
            description: root.sections
                ? i18nd("dev.xarbit.appgrid", "The category sections list every app already, so they have no such tab. It is there with another arrangement, under Appearance → Grid.")
                : i18nd("dev.xarbit.appgrid", "A tab with every app you have installed. Without it AppGrid opens on a category.")
        }
        FeatureSwitch {
            configuration: root.configuration
            revision: root.revision
            key: "enableFavorites"
            name: i18nd("dev.xarbit.appgrid", "Favorites")
            iconName: "bookmarks-symbolic"
            technology: "KActivities"
            description: i18nd("dev.xarbit.appgrid", "Your apps, files and links in one place, the same list as in Kickoff. Turning it off deletes nothing.")
        }
        FeatureSwitch {
            // KDE's search: off, no runner is loaded at all.
            configuration: root.configuration
            revision: root.revision
            key: "useExtraRunners"
            name: i18nd("dev.xarbit.appgrid", "Search beyond apps")
            iconName: "search-symbolic"
            technology: "KDE Search/KRunner"
            description: i18nd("dev.xarbit.appgrid", "Finds files, settings, calculations, web shortcuts and more, with KRunner's plugins.")
        }
        FeatureSwitch {
            configuration: root.configuration
            revision: root.revision
            key: "enableSearchCommands"
            name: i18nd("dev.xarbit.appgrid", "Terminal commands")
            iconName: "utilities-terminal-symbolic"
            technology: "KIO"
            description: i18nd("dev.xarbit.appgrid", "In the search, t: runs a command in the terminal: t:htop.")
        }
        FeatureSwitch {
            configuration: root.configuration
            revision: root.revision
            key: "enableUsageHistory"
            name: i18nd("dev.xarbit.appgrid", "Learn from app usage")
            iconName: "document-open-recent-symbolic"
            technology: "KActivities Stats"
            description: i18nd("dev.xarbit.appgrid", "Recently used apps, the Most Used order, and often used apps first in search. Off, AppGrid stops recording which apps you open.")
        }
        FeatureSwitch {
            configuration: root.configuration
            revision: root.revision
            key: "showNewAppBadge"
            name: i18nd("dev.xarbit.appgrid", "New app badges")
            iconName: "starred-symbolic"
            description: i18nd("dev.xarbit.appgrid", "Marks apps you installed in the last few days until you first open them.")
        }
        FeatureSwitch {
            configuration: root.configuration
            revision: root.revision
            key: "enableDiscover"
            name: i18nd("dev.xarbit.appgrid", "Software management")
            iconName: "plasmadiscover"
            technology: "Discover"
            description: i18nd("dev.xarbit.appgrid", "“Manage in Discover…” in the menu of the apps it can update or remove.")
        }
        FeatureSwitch {
            // The KDE menu's categories, edited in AppGrid
            // (docs/menu-editing.md). Off by default.
            configuration: root.configuration
            revision: root.revision
            key: "arrangeSystemCategories"
            name: i18nd("dev.xarbit.appgrid", "Live-edit the application menu")
            iconName: "application-menu-symbolic"
            // The menu every KDE launcher reads, not KMenuEdit: it is edited
            // here, in the launcher (owner, 2026-12-22).
            technology: "KDE Menu"
            description: i18nd("dev.xarbit.appgrid", "Move, rename and group its categories in AppGrid by drag and drop, as with the favorites. Kickoff and Kicker show it too; restore it with Restore below.")
        }
    }
    // The recents need All or the favourites (js/features.js): said where
    // they go (review 2026-12-20, UX S4).
    SettingNote {
        objectName: "noRecentsNote"
        Layout.maximumWidth: -1
        visible: { void root.revision; return root.configuration.enableUsageHistory && !root.configuration.enableFavorites && !root.allAppsThere }
        text: i18nd("dev.xarbit.appgrid", "Without the All applications tab and Favorites, there is no row of recently used apps.")
    }

    // -- System --
    SectionTitle {
        text: i18ndc("dev.xarbit.appgrid", "@title:group", "System")
        iconName: "configure-symbolic"
    }
    Kirigami.FormLayout {
        Layout.fillWidth: true
        twinFormLayouts: startupForm
        HelpCheckBox {
            id: checkForUpdates
            visible: root.isUniversalBuild === true
            Kirigami.FormData.label: i18nd("dev.xarbit.appgrid", "Updates:")
            text: i18nd("dev.xarbit.appgrid", "Check the AppGrid website for new releases")
            checked: { void root.revision; return root.configuration.checkForUpdates }
            onToggled: root.configuration.checkForUpdates = checked
            help: i18nd("dev.xarbit.appgrid", "Anonymous request once per day to %1. Shows a button among the actions when a new version is available; no automatic install.", "https://appgrid.xarbit.dev/api/latest.json")
        }
        // The shell the t: commands and the user's own actions run in. The
        // installed shells, and the stored one if it is not among them (set by
        // hand, or uninstalled): the box showed "Default" for it while the
        // launcher used it (review 2026-12-14 second round, F16-DS).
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
                ? i18nd("dev.xarbit.appgrid", "Runs what you type after t:, and your own actions.")
                : i18nd("dev.xarbit.appgrid", "Runs your own actions.") }
        }
        // The menu as it was before a change: offered while there is one,
        // with editing on or off - turned off, it is still the way back.
        QQC2.Button {
            id: restoreMenu
            objectName: "restoreMenu"
            visible: !!root.menuTree
            Kirigami.FormData.label: i18nd("dev.xarbit.appgrid", "Application menu:")
            text: i18ndc("dev.xarbit.appgrid", "@action:button", "Restore an Earlier Menu…")
            icon.name: "edit-undo-history"
            onClicked: menuStates.open()
        }
    }
    MenuStatesDialog {
        id: menuStates
        objectName: "menuStates"
        menuTree: root.menuTree
    }
}
