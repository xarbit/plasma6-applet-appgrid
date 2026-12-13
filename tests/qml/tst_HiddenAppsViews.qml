/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Both hidden-apps lists (the h: view and the settings page) load on their
    own model, and show their empty state with no launch state given.
*/

import QtQuick
import QtTest

TestCase {
    id: testCase
    name: "HiddenAppsViews"
    width: 400
    height: 400
    when: windowShown

    function load(path) {
        var c = Qt.createComponent(path)
        verify(c.status === Component.Ready, "load error: " + c.errorString())
        var view = createTemporaryObject(c, testCase, { launchState: null })
        verify(view)
        return view
    }

    function test_prefixView() {
        load("../../package/contents/ui/prefix/PrefixHiddenView.qml")
    }

    function test_settingsPage() {
        load("../../package/contents/ui/config/ConfigHiddenAppsContent.qml")
    }

    // Cancel / Reset in the daemon's settings window hide again what the page
    // unhid - only that: a hide made elsewhere meanwhile stays. Apply commits.
    function test_pageUnhidesCanBeUndoneAndCommitted() {
        var c = Qt.createComponent("../../package/contents/ui/config/ConfigHiddenAppsContent.qml")
        verify(c.status === Component.Ready, c.errorString())
        memoryLaunchState.hiddenApps = ["a.desktop", "b.desktop"]
        var page = createTemporaryObject(c, testCase, { launchState: memoryLaunchState })

        page.unhide(["a.desktop"])
        compare(memoryLaunchState.hiddenApps, ["b.desktop"])
        compare(page.unhiddenHere, ["a.desktop"])
        memoryLaunchState.hiddenApps = memoryLaunchState.hiddenApps.concat(["c.desktop"]) // the grid hides c
        page.restoreUnhidden()
        compare(memoryLaunchState.hiddenApps.slice().sort(), ["a.desktop", "b.desktop", "c.desktop"])
        compare(page.unhiddenHere.length, 0)

        page.unhide(memoryLaunchState.hiddenApps) // Unhide All
        compare(memoryLaunchState.hiddenApps.length, 0)
        page.commitUnhidden()
        page.restoreUnhidden()
        compare(memoryLaunchState.hiddenApps.length, 0, "committed unhides stand")
        memoryLaunchState.hiddenApps = []
    }
}
