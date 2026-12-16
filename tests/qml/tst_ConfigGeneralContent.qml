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

import "../../package/contents/ui/config"

TestCase {
    id: testCase
    name: "ConfigGeneralContent"
    when: windowShown

    // The settings the page reads, at their defaults.
    QtObject {
        id: configStub
        property int startTab: 0
        property string startCategory: ""
        property bool showCategoryBar: true
        property bool hideEmptyCategories: true
        property bool openCategoryOnHover: false
        property int categoryBarDisplay: 0
        property bool showRecentApps: true
        property int recentAppsCount: 0
        property bool hideFavoritesFromRecents: false
        property bool sortFavoritesAlphabetically: false
        property bool enableActivities: false
        property int sortMode: 0
        property int categoryView: 0
        property int iconSize: 1
        property int gridColumns: 7
        property int gridRows: 4
        property int openOnScreen: 0
        property int verticalOffset: 0
        property bool checkForUpdates: false
        property string terminalShell: ""
        property string menuLabel: ""
    }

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
        compare(box.currentText, "Spiele")
        configStub.startCategory = "Office"
        compare(box.currentText, "Büro")
        configStub.startTab = 0
        configStub.startCategory = ""
    }

    // One setting shows the apps flat, under category titles or in category
    // folders; the sort is the flat grid's, so it waits while a category
    // view shows (owner's decision 2026-12-15).
    function test_theViewIsOneSettingAndTheSortIsTheFlatGrids() {
        const page = createTemporaryObject(pageComponent, testCase)
        const view = findChild(page, "categoryView")
        const sort = findChild(page, "sortMode")
        verify(view && sort)
        compare(view.count, 3)
        verify(sort.enabled)
        configStub.categoryView = 2
        compare(view.currentIndex, 2)
        verify(!sort.enabled, "the folders follow the menu")
        configStub.categoryView = 0
        verify(sort.enabled)
        compare(sort.count, 2, "A-Z and Most Used")
    }

    // "Show recently used" is offered where the row can show: the category
    // titles have it whatever the (flat grid's) sort says. At the defaults
    // (Most used) it was greyed out there, the row shown, and no way to
    // turn it off (review 2026-12-15, F11-SO).
    function test_recentsAreOfferedWhereTheRowShows() {
        const page = createTemporaryObject(pageComponent, testCase)
        const recents = findChild(page, "showRecentApps")
        verify(recents)
        configStub.sortMode = 1
        configStub.categoryView = 1
        verify(recents.enabled, "the titles show the row")
        configStub.categoryView = 0
        verify(!recents.enabled, "flat, Most used: the frequent apps are at the top")
        configStub.sortMode = 0
        configStub.categoryView = 0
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

    // The spin boxes take their range from what they are given (review
    // 2026-12-15, F19-SO).
    function test_theRangesAreTheGivenOnes() {
        const page = createTemporaryObject(pageComponent, testCase, { ranges: { gridColumns: { min: 4, max: 9 },
            gridRows: { min: 2, max: 10 }, recentAppsCount: { min: 0, max: 30 }, verticalOffset: { min: -100, max: 100 } } })
        const columns = findChild(page, "gridColumns")
        compare(columns.from, 4)
        compare(columns.to, 9)
    }
}
