/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    The launcher's settings as the QML reads them (the ConfigCache `source`
    surface, AppGridConfig in the launcher): one stub for the tests that
    build the panel or the daemon window, so a key added to or removed from
    main.xml changes one place (review 2026-12-14 second round, E9-DS,
    D4-GLM).
*/

import QtQuick

QtObject {
    // Every key ConfigCache reads: a missing one reads undefined and lands on
    // false/0, which hid that favourite folders ship on. Not all at the
    // schema's defaults (main.xml): some are set for a quiet test window
    // (small icons, no recents); a test sets what it checks.
    property bool reduceGridSpacing: false
    property bool openCategoryOnHover: false
    property int categoryBarDisplay: 0
    property bool favoriteFoldersEnabled: true
    property bool enableActivities: false
    property var customHeaderActions: []
    property string menuButtonIcon: ""
    property string icon: ""
    property bool useCustomButtonImage: false
    property url customButtonImage: ""
    property string menuLabel: ""
    property int openOnScreen: 0
    property int daemonAtLogin: 0
    property bool showDividers: true
    property bool showSectionTitles: true
    property bool iconsOwnSpeed: false
    property bool showScrollbars: true
    property bool independentTextSize: false
    property int verticalOffset: 0
    property bool showTooltips: true
    property bool hoverHighlight: true
    property bool showNewAppBadge: true
    property bool iconShadow: false
    property int iconSize: 64
    property int recentAppsCount: 0
    property int hoverAnimation: 0
    property bool shakeOnOpen: false
    property int gridColumns: 6
    property int gridRows: 4
    property bool showCategoryBar: false
    property bool hideEmptyCategories: false
    property bool arrangeSystemCategories: false
    property int sortMode: 0
    property int categoryView: 0
    property bool showRecentApps: false
    property bool hideGridWhenEmpty: false
    property bool enableAllApps: true
    property bool enableSearchCommands: true
    property bool enableUsageHistory: true
    property bool enableFavorites: true
    property bool enableDiscover: true
    property int startTab: 0
    property string startCategory: ""
    property bool hideFavoritesFromRecents: false
    property bool loadWebIcons: false
    property bool sortFavoritesAlphabetically: false
    property bool hideLabelsOnFavorites: false
    property bool useExtraRunners: false
    property bool searchUsesFrecency: false
    property bool searchShowsHidden: false
    property bool searchDescribesByGenericName: false
    property string searchPlaceholder: ""
    property bool searchInlineCompletion: false
    property bool showSearchShortcuts: false
    property bool searchShowIcons: true
    property bool searchShowActions: true
    property bool hideMenuButtonLabel: false
    property string terminalShell: ""
    property var headerActions: []
    property var barPlacement: ["search", "categories", "apps", "actions"]
    property bool actionsBesideSearch: true
    property bool actionsBeforeSearch: false
    property int actionsAlignment: 0
    property bool showActions: true
    property bool headerButtonsAuto: true
    property int headerButtonsMax: 4
    property bool showActionLabels: false
    property bool checkForUpdates: false

    // What each key held when made - its default, or what the test case set
    // on it: restore() puts it back, so a test failing half way leaves the
    // next nothing of its own (review 2026-12-20, R8).
    property var _initial: ({})
    Component.onCompleted: _initial = _values()
    function _values() {
        const values = {}
        for (const key in this) {
            if (key.startsWith("_") || key === "objectName" || typeof this[key] === "function")
                continue
            values[key] = this[key]
        }
        return values
    }
    function restore() {
        for (const key in _initial) {
            if (this[key] !== _initial[key])
                this[key] = _initial[key]
        }
    }
}
