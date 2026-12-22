/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    The settings' Hidden Apps page: it loads with no launch state given, and
    shows the apps again.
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

    // Through the visual tree: a delegate's content item is not its child.
    function findVisual(item, name) {
        if (!item)
            return null
        if (item.objectName === name)
            return item
        // children is a list property, not an array: copy it.
        const kids = Array.from(item.children || []).concat(item.contentItem ? [item.contentItem] : [])
        for (let i = 0; i < kids.length; ++i) {
            const hit = findVisual(kids[i], name)
            if (hit)
                return hit
        }
        return null
    }

    function test_settingsPage() {
        load("../../package/contents/ui/config/ConfigHiddenAppsContent.qml")
    }

    // The page names no search prefix: h: is searched as any text since
    // 2.0 (review 2026-12-22, Z1).
    function test_thePageSendsNobodyToAPrefix() {
        const page = load("../../package/contents/ui/config/ConfigHiddenAppsContent.qml")
        const note = findChild(page, "hideHowNote")
        verify(note, "the note on how to hide")
        verify(!/\bh:/.test(note.text), note.text)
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

    // Two ids unhide those two, not all (review 2026-12-13, F1-14).
    function test_pageUnhidesExactlyWhatItIsGiven() {
        var c = Qt.createComponent("../../package/contents/ui/config/ConfigHiddenAppsContent.qml")
        verify(c.status === Component.Ready, c.errorString())
        memoryLaunchState.hiddenApps = ["a.desktop", "b.desktop", "c.desktop"]
        var page = createTemporaryObject(c, testCase, { launchState: memoryLaunchState })
        page.unhide(["a.desktop", "b.desktop"])
        compare(memoryLaunchState.hiddenApps, ["c.desktop"])
        page.commitUnhidden()
        memoryLaunchState.hiddenApps = []
    }

    // The page: their number, each app with a button to show it again, and
    // one for all; one no longer installed is forgotten instead.
    function test_pageShowsAppsAgain() {
        memoryLaunchState.hiddenApps = ["org.kde.dolphin.desktop", "gone-game.desktop"]
        const c = Qt.createComponent("../../package/contents/ui/config/ConfigHiddenAppsContent.qml")
        const page = createTemporaryObject(c, testCase.parent, { launchState: memoryLaunchState, width: 600, height: 400 })
        const count = findChild(page, "hiddenCount")
        compare(count.text, "2 hidden apps")
        const list = findChild(page, "hiddenList")
        verify(list)
        const rowOf = id => {
            for (let i = 0; i < list.count; ++i) {
                const row = list.itemAtIndex(i)
                if (row && row.storageId === id)
                    return row
            }
            return null
        }
        tryVerify(() => rowOf("gone-game.desktop") !== null)
        const forget = findVisual(rowOf("gone-game.desktop"), "unhideButton")
        compare(forget.text, "Forget")
        compare(forget.Accessible.name, "Forget " + rowOf("gone-game.desktop").name)
        mouseClick(forget)
        compare(memoryLaunchState.hiddenApps, ["org.kde.dolphin.desktop"])
        compare(count.text, "1 hidden app")
        findChild(page, "unhideAll").clicked()
        compare(memoryLaunchState.hiddenApps.length, 0)
        compare(count.text, "Hidden apps")
        page.restoreUnhidden()
        compare(memoryLaunchState.hiddenApps.length, 2, "Cancel hides them again")
        memoryLaunchState.hiddenApps = []
    }
}
