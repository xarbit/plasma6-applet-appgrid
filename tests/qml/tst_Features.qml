/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Coverage for Features.qml - what the launcher has (General - Features)
    and what follows from it: All, the forced category bar, and where the
    Recently Used row goes.
*/

import QtQuick
import QtTest

import "../../package/contents/ui/js/features.js" as FeatureRules

TestCase {
    name: "Features"

    Component {
        id: configComponent
        QtObject {
            property bool enableAllApps: true
            property bool showCategoryBar: false
            property bool showRecentApps: true
            property bool startWithFavorites: false
            property int sortMode: 0
        }
    }

    function build(config, props) {
        const c = Qt.createComponent("../../package/contents/ui/controllers/Features.qml")
        verify(c.status === Component.Ready, "component error: " + c.errorString())
        const p = props || {}
        p.settings = configComponent.createObject(null, config || {})
        return c.createObject(null, p)
    }

    // All off: the categories are the tabs, so the bar shows whatever its
    // setting; the recents go to the favourites - or nowhere without them.
    function test_withoutAll() {
        const f = build({ enableAllApps: false }, { favoritesModel: ({}), appUsage: ({}) })
        verify(!f.allApps)
        verify(f.categoriesAreTheTabs)
        verify(f.categoryBar, "the bar is the way to a category")
        verify(f.recents)
        verify(f.recentsOnFavorites)
        f.favoritesModel = null
        verify(!f.recents, "neither All nor favourites")
        verify(!f.recentsOnFavorites)
        f.destroy()
    }

    // The sections have no All (owner, 2026-12-20), whatever the switch;
    // they keep the bar optional - everything is a scroll away.
    function test_theSectionsHaveNoAll() {
        const f = build({}, { categorySections: true, favoritesModel: ({}) })
        verify(!f.allApps)
        verify(!f.categoriesAreTheTabs, "none picked is their top")
        verify(!f.categoryBar)
        verify(f.recentsOnFavorites, "the recents are the favourites'")
        f.categorySections = false
        verify(f.allApps)
        verify(!f.recentsOnFavorites, "on All again")
        f.destroy()
    }

    // A start category: with the bar, or in the sections - a scroll away -
    // even without it (review 2026-12-20: the settings offered one the
    // launcher then dropped).
    function test_aStartCategory() {
        const f = build({}, { categorySections: true })
        verify(!f.categoryBar)
        verify(f.categoryStart)
        f.categorySections = false
        verify(!f.categoryStart, "the flat grid without the bar: no way back out")
        f.settings.enableAllApps = false
        verify(f.categoryStart, "the categories are the tabs")
        f.destroy()
    }

    // The usage history switched off: no Recently Used row anywhere, and no
    // Most Used - the stored sort is kept, alphabetical is shown.
    function test_withoutTheUsageHistory() {
        const f = build({ sortMode: 1 }, { favoritesModel: ({}), appUsage: ({}) })
        verify(f.recents)
        compare(f.sortMode, 1)
        f.appUsage = null
        verify(!f.usageHistory)
        verify(!f.recents)
        compare(f.sortMode, 0)
        compare(f.settings.sortMode, 1, "kept")
        f.destroy()
    }

    // The launcher starts on the favourites only while they are there;
    // the Favorites & Recent page shows while it has the favourites or a
    // place for the recents (review 2026-12-20).
    function test_startAndThePage() {
        const f = build({ startWithFavorites: true }, { appUsage: ({}) })
        verify(!f.startOnFavorites, "chosen, but no favourites")
        f.favoritesModel = ({})
        verify(f.startOnFavorites)
        f.destroy()
        compare(FeatureRules.favoritesPage({ favorites: true }), true)
        compare(FeatureRules.favoritesPage({ favorites: false, enableAllApps: true, usageHistory: true }), true)
        compare(FeatureRules.favoritesPage({ favorites: false, enableAllApps: true, usageHistory: false }), false)
        compare(FeatureRules.favoritesPage({ favorites: false, enableAllApps: false, usageHistory: true }), false)
        compare(FeatureRules.favoritesPage({ favorites: false, enableAllApps: true, sections: true, usageHistory: true }), false)
    }

    // With All: the bar as set, the recents on All unless the launcher
    // starts on the favourites - and only where those are there.
    function test_withAll() {
        const f = build({ showCategoryBar: true, startWithFavorites: true })
        verify(f.allApps)
        verify(f.categoryBar)
        verify(!f.favorites)
        verify(!f.recentsOnFavorites, "no favourites: the recents stay on All")
        f.favoritesModel = ({})
        verify(f.recentsOnFavorites)
        f.settings.showRecentApps = false
        verify(!f.recents)
        f.destroy()
    }
}
