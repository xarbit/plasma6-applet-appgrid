/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Coverage for ConfigGeneralContent.qml's "Start with" choice (#222): one
    choice of All, Favorites or a category, stored as startTab and
    startCategory - each choice taking at once, from whatever was chosen
    before.
*/

import QtQuick
import QtTest
import "config_ranges.js" as ConfigRanges
import "stubs"

import "../../package/contents/ui/config"

TestCase {
    id: testCase
    name: "ConfigGeneralContent"
    when: windowShown

    // The settings the page reads, at their defaults.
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
    }

    function cleanup() { configStub.restore() }

    // The menu's categories, which change as apps come and go.
    QtObject {
        id: menuCategories
        readonly property var base: [{ name: "Games", icon: "applications-games", key: "Games" },
                                     { name: "Office", icon: "applications-office", key: "Office" }]
        property var list: base
    }

    Component {
        id: pageComponent
        ConfigGeneralContent {
            configuration: configStub
            ranges: ConfigRanges.ranges
            showWidgetSettings: false
            categoryList: () => menuCategories.list
        }
    }

    // The pages the other settings moved to (the settings reorganised).
    Component {
        id: appearanceComponent
        ConfigAppearanceContent {
            width: 600
            height: 800
            configuration: configStub
            ranges: ConfigRanges.ranges
        }
    }
    Component {
        id: favoritesComponent
        ConfigFavoritesContent {
            configuration: configStub
            ranges: ConfigRanges.ranges
        }
    }
    // A German UI: the bar says "Spiele", the setting keeps the key.
    Component {
        id: keyedPageComponent
        ConfigGeneralContent {
            configuration: configStub
            ranges: ConfigRanges.ranges
            showWidgetSettings: false
            categoryList: () => [{ name: "Spiele", icon: "applications-games", key: "Games" },
                                 { name: "Büro", icon: "applications-office", key: "Office" }]
        }
    }

    Component {
        id: markupPageComponent
        ConfigGeneralContent {
            configuration: configStub
            ranges: ConfigRanges.ranges
            showWidgetSettings: false
            categoryList: () => [{ name: "<b>Spiele</b>", icon: "applications-games", key: "Games" }]
        }
    }

    // A category's name comes from a .directory file: in the box's list it
    // is text, never markup (review 2026-12-27, F1-4-DS).
    function test_aCategoryNameInTheListIsNoMarkup() {
        configStub.startTab = 0
        configStub.startCategory = ""
        const page = createTemporaryObject(markupPageComponent, testCase)
        const box = startBox(page)
        box.popup.open()
        tryVerify(() => !!findChild(box.popup.contentItem, "startTabRow"))
        const rows = []
        for (let i = 0; i < box.count; ++i) {
            const r = box.popup.contentItem.itemAtIndex ? box.popup.contentItem.itemAtIndex(i) : null
            if (r)
                rows.push(r.text)
        }
        verify(rows.length > 0, "the rows are there")
        verify(rows.every(t => t.indexOf("<b>") < 0), "no tag Qt would read: " + rows)
        verify(rows.some(t => t.indexOf("Spiele") >= 0), "the name is shown: " + rows)
        box.popup.close()
    }

    function startBox(page) {
        return findChild(page, "startTab")
    }

    // As the user does, by keyboard: a step at a time, each one a choice
    // (assigning currentIndex would break the binding the bug lives in).
    function choose(box, value) {
        box.forceActiveFocus()
        const target = box.indexOfValue(value)
        for (let step = 0; step < 10 && box.currentIndex !== target; ++step)
            keyClick(box.currentIndex < target ? Qt.Key_Down : Qt.Key_Up)
    }

    // Favorites, then a category (the step that came out as All), and back -
    // every choice sticks at once.
    // General - Features: each switch shows the setting and writes it.
    function test_theFeatureSwitches_data() {
        return ["enableAllApps", "enableUsageHistory", "enableFavorites", "useExtraRunners", "enableSearchCommands", "showNewAppBadge", "enableDiscover"].map(key => ({ tag: key, key: key }))
    }
    // Each feature says what it does, always shown under its name, and is
    // read with it; its KDE technology stands beside the name.
    function test_eachFeatureSaysWhatItDoes_data() {
        return ["enableAllApps", "enableFavorites", "enableUsageHistory", "useExtraRunners", "enableSearchCommands", "showNewAppBadge", "enableDiscover",
                "arrangeSystemCategories"].map(key => ({ tag: key, key: key }))
    }
    function test_eachFeatureSaysWhatItDoes(data) {
        const page = createTemporaryObject(pageComponent, testCase)
        const note = findChild(page, data.key + "Description")
        verify(note, "described")
        verify(note.text.length > 20 && note.text.length < 160, "a sentence or two: " + note.text)
        const box = findChild(page, data.key)
        compare(box.Accessible.description, note.text)
        const technology = findChild(page, data.key + "Technology").text
        verify(technology === "" ? !box.Accessible.name.includes("(") : box.Accessible.name.endsWith("(" + technology + ")"), box.Accessible.name)
    }
    function test_theFeatureSwitches(data) {
        configStub[data.key] = true
        const page = createTemporaryObject(pageComponent, testCase)
        const box = findChild(page, data.key)
        verify(box)
        verify(box.checked, "shows the setting")
        box.toggle()
        box.toggled()
        compare(configStub[data.key], false)
        configStub[data.key] = true
        verify(box.checked)
    }

    // The row is the switch's too; one that cannot be switched stays.
    function test_aClickOnTheRowSwitches() {
        configStub.enableDiscover = true
        const page = createTemporaryObject(pageComponent, testCase.parent, { width: 640 })
        const words = findChild(page, "enableDiscoverDescription")
        tryVerify(() => words.width > 0)
        mouseClick(words, 5, 5)
        compare(configStub.enableDiscover, false)
        verify(!findChild(page, "enableDiscover").checked)
        mouseClick(findChild(page, "enableDiscover"))
        compare(configStub.enableDiscover, true, "the switch itself once, not twice")
        configStub.categoryView = 1
        configStub.enableAllApps = true
        mouseClick(findChild(page, "enableAllAppsDescription"), 5, 5)
        compare(configStub.enableAllApps, true, "the sections have no All tab to switch")
        configStub.categoryView = 0
    }

    // Compact mode is picked as a picture; the pictures and the one of the
    // position show where the launcher opens.
    function test_howItOpensIsPictured() {
        configStub.hideGridWhenEmpty = false
        configStub.verticalOffset = 0
        const page = createTemporaryObject(pageComponent, testCase.parent, { width: 640 })
        const whole = findChild(page, "openAs0")
        const bar = findChild(page, "openAs1")
        verify(whole.chosen && !bar.chosen)
        tryVerify(() => bar.width > 0)
        mouseClick(bar)
        compare(configStub.hideGridWhenEmpty, true)
        verify(bar.chosen && !whole.chosen)
        const launcher = findChild(findChild(page, "positionPicture"), "launcherInPicture")
        const middle = launcher.y
        configStub.verticalOffset = -100
        verify(launcher.y < middle)
        configStub.verticalOffset = 100
        verify(launcher.y > middle)
        configStub.verticalOffset = 0
        configStub.hideGridWhenEmpty = false
    }

    function test_eachChoiceTakes() {
        configStub.startTab = 0
        configStub.startCategory = ""
        const page = createTemporaryObject(pageComponent, testCase)
        const box = startBox(page)
        verify(box)
        compare(box.currentText, "All applications")

        choose(box, box.favoritesValue)
        compare(configStub.startTab, 1)
        compare(box.currentText, "Favorites")

        choose(box, "Games")
        compare(configStub.startTab, 2, "a category after Favorites")
        compare(configStub.startCategory, "Games")
        compare(box.currentText, "Games")

        choose(box, "Office")
        compare(configStub.startCategory, "Office")
        compare(box.currentText, "Office")

        choose(box, box.favoritesValue)
        compare(configStub.startTab, 1)
        compare(configStub.startCategory, "")

        choose(box, "")
        compare(configStub.startTab, 0)
        compare(box.currentText, "All applications")
    }

    // The categories are offered as the start tab only with the category
    // bar, the way back out of one - a setting of the Appearance page now.
    function test_theCategoriesNeedTheBar() {
        configStub.startTab = 0
        configStub.showCategoryBar = true
        const page = createTemporaryObject(pageComponent, testCase)
        const box = startBox(page)
        compare(box.count, 4, "All, Favorites, Games, Office")
        configStub.showCategoryBar = false
        compare(box.count, 2, "All and Favorites")
        configStub.showCategoryBar = true
    }

    // Without All - switched off, or the category sections, which have none
    // (owner, 2026-12-20) - the box offers the favourites and the
    // categories, the bar or not, and a stored "All" shows as the first
    // category, where the launcher opens then. In the sections the switch
    // is greyed (its note: tst_ConfigHints).
    function test_withoutAllTheBoxOffersTheCategories() {
        configStub.startTab = 0
        configStub.showCategoryBar = false
        configStub.enableAllApps = false
        const page = createTemporaryObject(pageComponent, testCase)
        const box = startBox(page)
        compare(box.count, 3, "Favorites, Games, Office")
        compare(box.currentValue, "Games")
        configStub.enableAllApps = true
        configStub.categoryView = 1
        compare(box.count, 3, "the sections: no All either")
        verify(!findChild(page, "enableAllApps").enabled)
        configStub.categoryView = 0
        verify(findChild(page, "enableAllApps").enabled)
        compare(box.count, 2, "All and Favorites: the bar is off")
        configStub.showCategoryBar = true
    }

    // The rows change under a stored category (a category the menu gained
    // ahead of it): the box still shows that category (review 2026-12-13,
    // F12-GLM).
    function test_theBoxFollowsItsRowsChanging() {
        configStub.startTab = 2
        configStub.startCategory = "Office"
        const page = createTemporaryObject(pageComponent, testCase)
        const box = startBox(page)
        compare(box.currentValue, "Office")
        menuCategories.list = [{ name: "Development", icon: "applications-development", key: "Development" }].concat(menuCategories.base)
        compare(box.currentValue, "Office", "the same category, on its new row")
        menuCategories.list = menuCategories.base
        configStub.startTab = 0
        configStub.startCategory = ""
    }

    // The setting stores the key, not the translated name, and the box
    // shows the name of a stored key (review 2026-12-13, Z1-DS).
    function test_theKeyIsStoredNotTheName() {
        configStub.startTab = 0
        configStub.startCategory = ""
        const page = createTemporaryObject(keyedPageComponent, testCase)
        const box = startBox(page)
        choose(box, "Games")
        compare(configStub.startCategory, "Games")
        compare(box.currentValue, "Games")
        configStub.startCategory = "Office"
        compare(box.currentText, "Büro")
        configStub.startTab = 0
        configStub.startCategory = ""
    }

    // One setting shows the apps flat, under category titles or in category
    // folders; the sort is the flat grid's, so it waits while a category
    // view shows (owner's decision 2026-12-15).
    // Arranging the system categories: in every arrangement (each offers
    // what it shows), its reach said under it whatever the choice.
    function test_arrangingTheSystemCategories() {
        // Under the window: a page under the invisible test case is never visible.
        // A core feature now: on the General page.
        const page = createTemporaryObject(pageComponent, testCase.parent)
        const box = findChild(page, "arrangeSystemCategories")
        const description = findChild(page, "arrangeSystemCategoriesDescription")
        verify(box, "the box")
        verify(description, "the description")
        configStub.arrangeSystemCategories = false
        page.revision++
        verify(!box.checked, "off by default")
        for (let view = 0; view < 3; ++view) {
            configStub.categoryView = view
            verify(box.enabled, "arrangement " + view)
            verify(description.visible, "described in arrangement " + view)
            verify(description.text.indexOf("Kickoff") >= 0, description.text)
        }
        configStub.categoryView = 0
        mouseClick(box)
        verify(configStub.arrangeSystemCategories, "switched on")
        mouseClick(box)
        verify(!configStub.arrangeSystemCategories, "switched off")
    }

    // "Show recently used" is offered in every arrangement and sort: the
    // row shows in all of them (review 2026-12-15, F11-SO: greyed out with
    // the row shown, there was no way to turn it off).
    function test_recentsAreOfferedEverywhere() {
        const page = createTemporaryObject(favoritesComponent, testCase)
        const recents = findChild(page, "showRecentApps")
        verify(recents)
        for (const sort of [0, 1]) {
            for (const view of [0, 1, 2]) {
                configStub.sortMode = sort
                configStub.categoryView = view
                verify(recents.enabled, "sort " + sort + ", arrangement " + view)
            }
        }
        configStub.sortMode = 0
        configStub.categoryView = 0
    }

    // "Scale the whole launcher" is the setting said the positive way: it
    // shows, and writes, the opposite of independentTextSize.
    function test_scalingTheWholeLauncherIsTheOppositeOfIconsOnly() {
        configStub.independentTextSize = false
        const page = createTemporaryObject(appearanceComponent, testCase)
        const box = findChild(page, "scaleWholeLauncher")
        verify(box)
        verify(box.checked)
        box.toggle()
        box.toggled()
        compare(configStub.independentTextSize, true)
        configStub.independentTextSize = false
        verify(box.checked)
    }

    // A stored shell the system does not list is shown, not "Default"
    // (review 2026-12-14 second round, F16-DS).
    function test_anUnlistedShellIsShown() {
        configStub.terminalShell = "/opt/fish/bin/fish"
        const page = createTemporaryObject(pageComponent, testCase, { availableShells: ["/bin/bash"] })
        const box = findChild(page, "terminalShell")
        verify(box)
        compare(box.currentText, "/opt/fish/bin/fish")
        configStub.terminalShell = "/bin/bash"
        compare(box.currentText, "/bin/bash")
        configStub.terminalShell = ""
        compare(box.currentIndex, 0)
    }

    // The owner's order (2026-12-21): the start before the features, the
    // shell and the menu's way back at the end. Each title sits at the left
    // edge of its page, across both columns.
    function test_theGroupsInTheirOrder() {
        const page = createTemporaryObject(pageComponent, testCase.parent, {
            width: 700, showWidgetSettings: true, isUniversalBuild: true,
            menuTree: { savedStates: () => [], restoreState: id => false } })
        const titles = []
        const walk = item => {
            if (item instanceof SectionTitle && item.visible)
                titles.push(item)
            for (const child of item.children)
                walk(child)
        }
        walk(page)
        tryVerify(() => titles[titles.length - 1].mapToItem(page, 0, 0).y > 0)
        titles.sort((a, b) => a.mapToItem(page, 0, 0).y - b.mapToItem(page, 0, 0).y)
        compare(titles.map(title => title.text), ["Button & Launch", "Window & Position", "Startup", "Optional Features", "System"])
        const left = titles[0].mapToItem(page, 0, 0).x
        const label = findChild(page, "startTab")
        for (const title of titles) {
            compare(title.horizontalAlignment, Text.AlignLeft)
            compare(title.mapToItem(page, 0, 0).x, left)
            verify(left < label.mapToItem(page, 0, 0).x, "left of the settings' column")
        }
    }

    // The spin boxes take their range from what they are given (review
    // 2026-12-15, F19-SO).
    function test_theRangesAreTheGivenOnes() {
        const page = createTemporaryObject(appearanceComponent, testCase, { ranges: { gridColumns: { min: 4, max: 9 },
            gridRows: { min: 2, max: 10 }, recentAppsCount: { min: 0, max: 30 }, verticalOffset: { min: -100, max: 100 } } })
        const columns = findChild(page, "gridColumns")
        compare(columns.from, 4)
        compare(columns.to, 9)
    }
}
