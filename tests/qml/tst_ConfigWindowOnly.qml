/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    The settings that only reach the launcher window - the screen it opens
    on, its vertical position, compact mode (all on the General page) - are
    not offered when a Panel widget opened the settings: Plasma places its
    popup and always shows the grid. Opened from anywhere else, they are.
    The grid's columns and rows (the Appearance page) too: they size the
    launcher window, and the popup starts at the defaults and keeps the size
    it is dragged to (QA 2026-12-20, Kingproone).
*/

import QtQuick
import QtTest
import "../../package/contents/ui/js/constants.js" as Const
import "config_ranges.js" as ConfigRanges
import "stubs"

import "../../package/contents/ui/config"

TestCase {
    id: testCase
    name: "ConfigWindowOnly"
    when: windowShown

    // The one settings stub (review 2026-12-15, F17-SO).
    ConfigStub {
        id: configStub
        // The pages' tests start from these, not the schema's defaults.
        showCategoryBar: true
        hideEmptyCategories: true
        arrangeSystemCategories: false
        showRecentApps: true
        iconSize: 1
        gridColumns: 7
        favoriteFoldersEnabled: false
        showDividers: false
    }

    Component {
        id: generalComponent
        ConfigGeneralContent {
            configuration: configStub
            ranges: ConfigRanges.ranges
            showWidgetSettings: false
            categoryList: () => []
        }
    }
    Component {
        id: appearanceComponent
        ConfigAppearanceContent {
            configuration: configStub
            ranges: ConfigRanges.ranges
            width: 600
            height: 800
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
        const layout = createTemporaryObject(appearanceComponent, testCase.parent, { gridSizeSettings: data.window })
        verify(general && layout)
        compare(findChild(layout, "gridColumns").visible, data.window)
        compare(findChild(layout, "gridRows").visible, data.window)
        compare(findChild(general, "openOnScreen").visible, data.window)
        compare(findChild(general, "verticalOffset").visible, data.window)
        compare(findChild(general, "hideGridWhenEmpty").visible, data.window)
        compare(findChild(general, "positionPicture").visible, data.window)
        // What the popup does honour stays in both cases.
        verify(findChild(general, "startTab").visible)
        // So does compact mode's own shortcut: it opens the launcher window
        // whatever the panel has (owner, 2026-12-21).
        verify(findChild(general, "compactShortcut").visible)
        // And whether the launcher is ready at login: the settings decide it
        // for both.
        verify(findChild(general, "daemonAtLogin").visible)
    }

    // Ready at login: the rows in the order of the setting's values.
    function test_readyAtLogin() {
        const general = createTemporaryObject(generalComponent, testCase.parent)
        const combo = findChild(general, "daemonAtLogin")
        compare(combo.currentIndex, 0)
        combo.activated(2)
        compare(configStub.daemonAtLogin, 2)
        configStub.daemonAtLogin = 1
        compare(combo.currentIndex, 1)
        configStub.daemonAtLogin = 0
    }

    // The hover animation is chosen by its value, not its place in the list:
    // the stored number and the row it names stay one, whatever order the
    // list shows (review 2026-12-15, F19-SO).
    function test_theHoverAnimationIsChosenByValue() {
        configStub.hoverAnimation = Const.HoverAnimation.Shuffle
        const appearance = createTemporaryObject(appearanceComponent, testCase.parent)
        const combo = findChild(appearance, "hoverAnimation")
        verify(combo)
        compare(combo.currentValue, Const.HoverAnimation.Shuffle)
        combo.currentIndex = combo.indexOfValue(Const.HoverAnimation.Grow)
        combo.activated(combo.currentIndex)
        compare(configStub.hoverAnimation, Const.HoverAnimation.Grow)
        configStub.hoverAnimation = 0
    }
}
