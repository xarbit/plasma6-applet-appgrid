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
    // A test failing half way leaves the next nothing of its own.
    function cleanup() {
        configStub.restore()
    }

    Component {
        id: favoritesComponent
        ConfigFavoritesContent { configuration: configStub; ranges: ConfigRanges.ranges; width: 600; height: 800 }
    }
    Component {
        id: appearanceComponent
        ConfigAppearanceContent { configuration: configStub; ranges: ConfigRanges.ranges; width: 600; height: 800 }
    }
    Component {
        id: searchComponent
        ConfigSearchContent { configuration: configStub; width: 600; height: 800 }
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

    // "Restore an earlier menu…": only where the host gives the menu tree;
    // it opens the states.
    function test_theMenuCanBeRestored() {
        // In the window's scene: visible is the item's own there.
        const none = createTemporaryObject(generalComponent, testCase.parent)
        verify(!findChild(none, "restoreMenu").visible, "no menu tree: not offered")
        const tree = { savedStates: () => [], restoreState: id => false }
        const page = createTemporaryObject(generalComponent, testCase.parent, { menuTree: tree })
        const button = findChild(page, "restoreMenu")
        verify(button.visible)
        button.clicked()
        const dialog = findChild(page, "menuStates")
        tryCompare(dialog, "opened", true)
        compare(dialog.menuTree, tree)
        dialog.close()
    }

    // Sorted is the one grid only: the sort is not there in the others,
    // whose order is the menu editor's (owner, 2026-12-21).
    function test_theSortIsTheOneGrids() {
        configStub.categoryView = 0
        const box = hint(appearanceComponent, "sortMode")
        verify(box.visible)
        compare(box.count, 2, "A-Z and Most Used")
        for (const view of [1, 2]) {
            configStub.categoryView = view
            verify(!box.visible)
        }
        configStub.categoryView = 0
        verify(box.visible)
    }

    function test_theBarsSettingsWaitForTheBar() {
        configStub.showCategoryBar = true
        const label = hint(appearanceComponent, "categoryBarHint")
        verify(!label.visible)
        configStub.showCategoryBar = false
        verify(label.visible)
        configStub.showCategoryBar = true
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

    // KDE's search off (General - Features): its plugin button goes with it.
    function test_thePluginButtonGoesWithTheSearch() {
        configStub.useExtraRunners = true
        const button = hint(searchComponent, "searchPlugins")
        verify(button.visible)
        configStub.useExtraRunners = false
        verify(!button.visible)
        configStub.useExtraRunners = true
    }

    // The category sections have no All (owner, 2026-12-20): the switch's
    // note says why it is greyed there.
    function test_theSectionsSayTheyHaveNoAll() {
        const label = hint(generalComponent, "enableAllAppsDescription")
        verify(label.text.indexOf("sections") < 0)
        configStub.categoryView = 1
        verify(label.text.indexOf("sections") >= 0, label.text)
        configStub.categoryView = 0
    }

    // Without All the bar always shows where the tabs pick the view: its
    // switch is on and greyed, and what needs it is on - not in the sections.
    function test_withoutAllTheBarIsNoChoice() {
        configStub.showCategoryBar = false
        configStub.enableAllApps = false
        const page = createTemporaryObject(appearanceComponent, testCase.parent)
        tryVerify(() => findChild(page, "showCategoryBar") !== null)
        const bar = findChild(page, "showCategoryBar")
        verify(bar.checked && !bar.enabled)
        verify(findChild(page, "categoryBarForcedNote").visible)
        verify(!findChild(page, "categoryBarHint").visible, "nothing waits for the bar")
        configStub.categoryView = 1
        verify(bar.enabled && !bar.checked, "the sections keep the choice")
        configStub.categoryView = 0
        configStub.enableAllApps = true
        verify(bar.enabled)
        configStub.showCategoryBar = true
    }

    // The recents live on All or on the favourites: with neither, their
    // settings go too.
    function test_noRecentsWithoutAllOrFavorites() {
        configStub.showRecentApps = false
        const label = hint(favoritesComponent, "recentsOffHint")
        verify(label.visible)
        configStub.enableAllApps = false
        verify(label.visible, "the favourites hold them")
        configStub.enableFavorites = false
        verify(!label.visible)
        configStub.enableAllApps = true
        configStub.enableFavorites = true
        configStub.showRecentApps = true
    }

    // Without the usage history there is no Most Used and no ranking by
    // use: the sort and the search's switch go, and the recents' settings.
    function test_withoutTheUsageHistory() {
        const layout = createTemporaryObject(appearanceComponent, testCase.parent)
        const search = createTemporaryObject(searchComponent, testCase.parent)
        const recentsHint = hint(favoritesComponent, "recentsOffHint")
        configStub.showRecentApps = false
        verify(findChild(layout, "sortMode").visible)
        verify(findChild(search, "searchUsesFrecency").visible)
        verify(recentsHint.visible)
        configStub.enableUsageHistory = false
        verify(!findChild(layout, "sortMode").visible)
        verify(!findChild(search, "searchUsesFrecency").visible)
        verify(!recentsHint.visible)
        configStub.enableUsageHistory = true
        configStub.showRecentApps = true
    }

    // Without the search commands the shell runs the header actions only,
    // and the note says so.
    function test_theShellWithoutCommands() {
        const label = hint(generalComponent, "terminalShellNote")
        verify(label.text.indexOf("t:") >= 0)
        configStub.enableSearchCommands = false
        verify(label.text.indexOf("t:") < 0, label.text)
        configStub.enableSearchCommands = true
    }

    // Switched off, a page says where it went; the recents' place and the
    // activity scope follow what is there (review 2026-12-20).
    function test_whatIsOffIsSaid() {
        configStub.useExtraRunners = true
        const search = createTemporaryObject(searchComponent, testCase.parent)
        verify(!findChild(search, "searchPluginsOffNote").visible)
        configStub.useExtraRunners = false
        verify(findChild(search, "searchPluginsOffNote").visible)
        configStub.useExtraRunners = true

        const general = createTemporaryObject(generalComponent, testCase.parent)
        verify(!findChild(general, "noRecentsNote").visible)
        configStub.enableAllApps = false
        configStub.enableFavorites = false
        verify(findChild(general, "noRecentsNote").visible)
        configStub.enableUsageHistory = false
        verify(!findChild(general, "noRecentsNote").visible, "no history: nothing to say about its row")
        configStub.enableUsageHistory = true

        const favorites = createTemporaryObject(favoritesComponent, testCase.parent)
        const scope = findChild(favorites, "enableActivities")
        verify(scope.visible, "the recents are scoped too")
        configStub.enableUsageHistory = false
        verify(!scope.visible)
        configStub.enableFavorites = true
        verify(scope.visible)
        verify(!findChild(favorites, "hideFavoritesFromRecents").visible, "no recents section: none of it")
        configStub.enableUsageHistory = true
        configStub.enableAllApps = true
    }

    // Where a switch went, said (review 2026-12-20, UX N1, N7); each core
    // feature's note is read with its switch (N5).
    function test_theNotesOfTheUxReview() {
        configStub.enableAllApps = false
        const layout = createTemporaryObject(appearanceComponent, testCase.parent)
        verify(findChild(layout, "categoryBarForcedNote").visible)
        configStub.enableAllApps = true
        verify(!findChild(layout, "categoryBarForcedNote").visible)

        configStub.showRecentApps = true
        const favorites = createTemporaryObject(favoritesComponent, testCase.parent)
        verify(findChild(favorites, "recentsPlaceNote").visible)

        const general = createTemporaryObject(generalComponent, testCase.parent)
        const box = findChild(general, "enableFavorites")
        compare(box.Accessible.description, findChild(general, "enableFavoritesDescription").text)
    }

    // The stub puts back what a test changed (cleanup()).
    function test_theStubIsRestored() {
        const before = configStub.useExtraRunners
        configStub.useExtraRunners = !before
        configStub.headerActions = ["x"]
        configStub.restore()
        compare(configStub.useExtraRunners, before)
        compare(configStub.headerActions.length, 0)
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
