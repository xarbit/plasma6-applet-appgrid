/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Single read-side surface for the plasmoid configuration. Every
    QML consumer that needs a setting reads it through this object
    so the kcfg schema is documented in one place, the property
    types are explicit, and tests can swap `source` for a plain
    QObject stub without touching the consumers.

    Nothing here writes: the hidden apps are kept by LaunchStateStore in
    C++, how the apps were used by KActivities, and the settings pages
    write their own keys.
*/

import QtQuick

QtObject {
    id: cache

    // The live configuration object. Production wires
    // Plasmoid.configuration once at the root; tests pass a QObject
    // stub with the same property surface.
    required property var source

    // --- General / appearance ---

    readonly property string icon: source.icon
    readonly property bool useCustomButtonImage: source.useCustomButtonImage
    readonly property url customButtonImage: source.customButtonImage
    readonly property string menuLabel: source.menuLabel
    readonly property int openOnScreen: source.openOnScreen
    readonly property bool showDividers: source.showDividers
    readonly property bool showSectionTitles: source.showSectionTitles
    readonly property bool iconsOwnSpeed: source.iconsOwnSpeed
    readonly property bool showScrollbars: source.showScrollbars
    readonly property int verticalOffset: source.verticalOffset
    readonly property bool showTooltips: source.showTooltips
    // Read for the schema's sake (test_configkeys); the switch itself is
    // the controller's, which sends no new apps while it is off.
    readonly property bool showNewAppBadge: source.showNewAppBadge
    readonly property bool hoverHighlight: source.hoverHighlight
    readonly property bool iconShadow: source.iconShadow
    readonly property int iconSize: source.iconSize
    readonly property bool independentTextSize: source.independentTextSize
    readonly property bool reduceGridSpacing: source.reduceGridSpacing
    readonly property int hoverAnimation: source.hoverAnimation
    readonly property bool shakeOnOpen: source.shakeOnOpen

    // --- Grid layout ---

    readonly property int gridColumns: source.gridColumns
    readonly property int gridRows: source.gridRows
    readonly property bool showCategoryBar: source.showCategoryBar
    readonly property bool hideEmptyCategories: source.hideEmptyCategories
    readonly property bool arrangeSystemCategories: source.arrangeSystemCategories
    readonly property bool openCategoryOnHover: source.openCategoryOnHover
    readonly property int categoryBarDisplay: source.categoryBarDisplay
    readonly property int sortMode: source.sortMode
    readonly property int categoryView: source.categoryView
    readonly property bool showRecentApps: source.showRecentApps
    readonly property int recentAppsCount: source.recentAppsCount ?? 0
    readonly property bool hideFavoritesFromRecents: source.hideFavoritesFromRecents
    readonly property bool loadWebIcons: source.loadWebIcons
    readonly property bool hideGridWhenEmpty: source.hideGridWhenEmpty
    readonly property bool enableAllApps: source.enableAllApps
    readonly property bool enableSearchCommands: source.enableSearchCommands
    readonly property bool enableUsageHistory: source.enableUsageHistory
    readonly property bool enableFavorites: source.enableFavorites
    readonly property bool enableDiscover: source.enableDiscover
    // The start tab (#222): 0 All, 1 Favorites, 2 startCategory.
    readonly property int startTab: source.startTab || 0
    readonly property string startCategory: source.startCategory
    // The favourites start: placed first, with the recents row - as
    // stored; whether they are there is Features.startOnFavorites.
    readonly property bool startWithFavorites: startTab === 1

    // --- Favorites ---

    readonly property bool sortFavoritesAlphabetically: source.sortFavoritesAlphabetically
    readonly property bool hideLabelsOnFavorites: source.hideLabelsOnFavorites
    readonly property bool favoriteFoldersEnabled: source.favoriteFoldersEnabled
    readonly property bool enableActivities: source.enableActivities

    // Hidden apps are no longer here: they live in the shared
    // LaunchStateStore (appgridrc), synced straight into the model by
    // AppGridController, so every variant and the daemon share one list. The
    // recents and Most Used are KActivities' (AppUsage, #242).

    // --- Search / runners ---

    readonly property bool useExtraRunners: source.useExtraRunners
    readonly property bool searchUsesFrecency: source.searchUsesFrecency
    readonly property bool searchShowsHidden: source.searchShowsHidden
    readonly property bool searchDescribesByGenericName: source.searchDescribesByGenericName
    readonly property string searchPlaceholder: source.searchPlaceholder
    readonly property bool searchInlineCompletion: source.searchInlineCompletion
    readonly property bool showSearchShortcuts: source.showSearchShortcuts
    readonly property bool searchShowIcons: source.searchShowIcons
    readonly property bool searchShowActions: source.searchShowActions
    readonly property string terminalShell: source.terminalShell

    // --- Power / session ---

    readonly property list<string> headerActions: source.headerActions
    readonly property list<string> headerActionPositions: source.headerActionPositions
    readonly property list<string> barPlacement: source.barPlacement
    readonly property bool actionsBesideSearch: source.actionsBesideSearch
    readonly property bool actionsBeforeSearch: source.actionsBeforeSearch
    // Read at login only (LoginStart); here as every setting is.
    readonly property int daemonAtLogin: source.daemonAtLogin
    readonly property int actionsAlignment: source.actionsAlignment
    readonly property bool showActions: source.showActions
    readonly property bool headerButtonsAuto: source.headerButtonsAuto
    readonly property int headerButtonsMax: source.headerButtonsMax
    readonly property var customHeaderActions: source.customHeaderActions || []
    readonly property string menuButtonIcon: source.menuButtonIcon
    readonly property bool showActionLabels: source.showActionLabels
    readonly property bool hideMenuButtonLabel: source.hideMenuButtonLabel

    // --- Update checker (universal builds) ---

    readonly property bool checkForUpdates: source.checkForUpdates
}
