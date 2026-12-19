/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    A greyed-out setting says why, and where to change that, under it - only
    while it is greyed out. One test per dependency: the setting it waits
    for off, the hint shows; on, it goes.
*/

import QtQuick
import QtTest
import "config_ranges.js" as ConfigRanges
import "stubs"

import "../../package/contents/ui/config"

TestCase {
    id: testCase
    name: "ConfigHints"
    when: windowShown

    ConfigStub { id: configStub }

    Component {
        id: layoutComponent
        ConfigLayoutContent { configuration: configStub; ranges: ConfigRanges.ranges }
    }
    Component {
        id: favoritesComponent
        ConfigFavoritesContent { configuration: configStub; ranges: ConfigRanges.ranges }
    }
    Component {
        id: appearanceComponent
        ConfigAppearanceContent { configuration: configStub }
    }
    Component {
        id: searchComponent
        ConfigSearchContent { configuration: configStub }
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

    function hint(component, name) {
        const page = createTemporaryObject(component, testCase.parent)
        verify(page)
        const label = findChild(page, name)
        verify(label, name)
        return label
    }

    function test_theSortWaitsForOneGrid() {
        configStub.categoryView = 0
        const label = hint(layoutComponent, "sortModeHint")
        verify(!label.visible)
        configStub.categoryView = 2
        verify(label.visible)
        configStub.categoryView = 0
    }

    function test_theBarsSettingsWaitForTheBar() {
        configStub.showCategoryBar = true
        const label = hint(layoutComponent, "categoryBarHint")
        verify(!label.visible)
        configStub.showCategoryBar = false
        verify(label.visible)
        configStub.showCategoryBar = true
    }

    // The reason is on other pages: the hint names them.
    function test_theRecentsSayWhyAndWhere() {
        configStub.categoryView = 0
        configStub.sortMode = 0
        configStub.startTab = 0
        const label = hint(favoritesComponent, "recentsUnavailable")
        verify(!label.visible)
        configStub.sortMode = 1
        verify(label.visible)
        verify(label.text.indexOf("Layout") >= 0, label.text)
        configStub.categoryView = 2
        verify(label.text.indexOf("Arrange apps") >= 0, label.text)
        configStub.sortMode = 0
        configStub.categoryView = 0
    }

    function test_theRowsSettingsWaitForTheRow() {
        configStub.showRecentApps = true
        const label = hint(favoritesComponent, "recentsOffHint")
        verify(!label.visible)
        configStub.showRecentApps = false
        verify(label.visible)
        configStub.showRecentApps = true
    }

    function test_theOpeningAnimationWaitsForAHoverAnimation() {
        configStub.hoverAnimation = 1
        const label = hint(appearanceComponent, "shakeOnOpenHint")
        verify(!label.visible)
        configStub.hoverAnimation = 0
        verify(label.visible)
        configStub.hoverAnimation = 1
    }

    function test_thePluginSettingsWaitForThePlugins() {
        configStub.useExtraRunners = true
        const label = hint(searchComponent, "searchPluginsHint")
        verify(!label.visible)
        configStub.useExtraRunners = false
        verify(label.visible)
        configStub.useExtraRunners = true
    }

    function test_aCategoryFirstNeedsTheBar() {
        configStub.showCategoryBar = true
        const label = hint(generalComponent, "startCategoryHint")
        verify(!label.visible)
        configStub.showCategoryBar = false
        verify(label.visible)
        configStub.showCategoryBar = true
    }
}
