/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    The Favorites & Recent page: each setting writes its key, said the
    positive way round where the key is not, and the preview shows it.
*/

import QtQuick
import QtTest
import "config_ranges.js" as ConfigRanges
import "stubs"

import "../../package/contents/ui/config"

TestCase {
    id: testCase
    name: "ConfigFavorites"
    when: windowShown
    width: 700
    height: 900

    ConfigStub {
        id: configStub
        showRecentApps: true
    }
    function cleanup() { configStub.restore() }

    Component {
        id: pageComponent
        ConfigFavoritesContent { configuration: configStub; ranges: ConfigRanges.ranges; width: 680; height: 900 }
    }
    function make() {
        const page = createTemporaryObject(pageComponent, testCase.parent)
        verify(page)
        return page
    }
    function shown(page) { return findChild(page, "favoritesPreview") }

    function test_theNamesAreTheOppositeOfHidden() {
        const page = make()
        const box = findChild(page, "favoriteNames")
        verify(box.checked)
        verify(shown(page).look.names)
        box.toggle()
        box.toggled()
        compare(configStub.hideLabelsOnFavorites, true)
        verify(!shown(page).look.names)
        configStub.hideLabelsOnFavorites = false
        verify(box.checked, "a Reset is followed")
    }

    // 0 is as many as fit; switched off, it starts at a row's five.
    function test_howManyRecents() {
        const page = make()
        const fit = findChild(page, "recentsFit")
        const spin = findChild(page, "recentAppsCount")
        verify(fit.checked && !spin.enabled)
        fit.toggle()
        fit.toggled()
        compare(configStub.recentAppsCount, 5)
        verify(spin.enabled)
        compare(spin.from, 1)
        spin.decrease()
        spin.decrease()
        spin.valueModified()
        compare(configStub.recentAppsCount, 3)
        compare(shown(page).recentsShown.length, 3)
        fit.toggle()
        fit.toggled()
        compare(configStub.recentAppsCount, 0)
        compare(shown(page).recentsShown.length, 5)
        // Back to a number: the one it was.
        fit.toggle()
        fit.toggled()
        compare(configStub.recentAppsCount, 3)
    }

    function test_theActivities() {
        const page = make()
        const same = findChild(page, "activitiesSame")
        const own = findChild(page, "activitiesOwn")
        verify(same.checked && !own.checked)
        own.click()
        compare(configStub.enableActivities, true)
        verify(own.checked && !same.checked)
        // One that is on stays on; what is stored is followed after a click.
        own.click()
        verify(own.checked)
        configStub.enableActivities = false
        verify(same.checked && !own.checked)
        same.click()
        compare(configStub.enableActivities, false)
    }

    function test_thePreviewShowsIt() {
        const page = make()
        const preview = shown(page)
        const names = () => preview.favoritesShown.map(app => app[0])
        compare(names()[0], "Work")
        const own = names()
        configStub.sortFavoritesAlphabetically = true
        verify(names().join() !== own.join())
        compare(names().slice(1), names().slice(1).sort((a, b) => a.toLowerCase() < b.toLowerCase() ? -1 : 1))
        configStub.favoriteFoldersEnabled = false
        verify(names().indexOf("Work") < 0)
        compare(names().length, 5)
        verify(preview.recentsShown.some(app => app[0] === "Dolphin"))
        configStub.hideFavoritesFromRecents = true
        verify(!preview.recentsShown.some(app => app[0] === "Dolphin"))
        configStub.showRecentApps = false
        verify(!findChild(preview, "previewRecents").visible)
        // The favourites switched off: only the recents, all of them.
        configStub.showRecentApps = true
        configStub.enableFavorites = false
        verify(!findChild(preview, "previewFavorites").visible)
        verify(preview.recentsShown.some(app => app[0] === "Dolphin"))
    }
}
