/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    The settings that only reach the launcher window - the screen it opens
    on, its vertical position, compact mode - are not offered when a Panel
    widget opened the settings: Plasma places its popup and always shows the
    grid. Opened from anywhere else, they are. The grid's columns and rows
    show either way: the Panel widget's popup lays out the columns and sizes
    its body to the rows (#205).
*/

import QtQuick
import QtTest

import "../../package/contents/ui/config"

TestCase {
    id: testCase
    name: "ConfigWindowOnly"
    when: windowShown

    QtObject {
        id: configStub
        property int startTab: 0
        property string startCategory: ""
        property bool showCategoryBar: true
        property bool useSystemCategories: false
        property bool categoryFoldersEnabled: false
        property bool hideEmptyCategories: true
        property bool openCategoryOnHover: false
        property int categoryBarDisplay: 0
        property bool showRecentApps: true
        property int recentAppsCount: 0
        property bool hideFavoritesFromRecents: false
        property bool sortFavoritesAlphabetically: false
        property bool enableActivities: false
        property int sortMode: 0
        property int iconSize: 1
        property int gridColumns: 7
        property int gridRows: 4
        property int openOnScreen: 0
        property int verticalOffset: 0
        property bool checkForUpdates: false
        property string terminalShell: ""
        property string menuLabel: ""
        property bool favoriteFoldersEnabled: false
        property bool hideGridWhenEmpty: false
        property bool hideLabelsOnFavorites: false
        property int hoverAnimation: 0
        property bool hoverHighlight: true
        property bool iconShadow: false
        property bool independentTextSize: false
        property bool reduceGridSpacing: false
        property bool shakeOnOpen: false
        property bool showDividers: false
        property bool showNewAppBadge: true
        property bool showScrollbars: true
        property bool showTooltips: true
    }

    Component {
        id: generalComponent
        ConfigGeneralContent {
            configuration: configStub
            showWidgetSettings: false
            categoriesFor: systemMode => []
        }
    }
    Component {
        id: appearanceComponent
        ConfigAppearanceContent {
            configuration: configStub
        }
    }

    function test_windowOnlySettings_data() {
        return [
            { tag: "from the launcher window", window: true },
            { tag: "from a Panel widget", window: false },
        ]
    }

    function test_windowOnlySettings(data) {
        const general = createTemporaryObject(generalComponent, testCase.parent, { launcherWindowSettings: data.window })
        const appearance = createTemporaryObject(appearanceComponent, testCase.parent, { launcherWindowSettings: data.window })
        verify(general && appearance)
        verify(findChild(general, "gridColumns").visible, "the popup lays out the columns")
        verify(findChild(general, "gridRows").visible, "the popup sizes its body to the rows")
        compare(findChild(general, "openOnScreen").visible, data.window)
        compare(findChild(general, "verticalOffset").visible, data.window)
        compare(findChild(appearance, "hideGridWhenEmpty").visible, data.window)
        // What the popup does honour stays in both cases.
        verify(findChild(general, "startTab").visible)
    }
}
