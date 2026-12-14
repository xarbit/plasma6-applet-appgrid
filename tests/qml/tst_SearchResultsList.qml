/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    SearchResultsList snaps the highlight to the best match when the query
    changes — but not when runner results arrive later for the same query,
    or Enter launches a row the user never chose.
*/

import QtQuick
import QtTest
import org.kde.plasma.components as PlasmaComponents

TestCase {
    id: testCase
    name: "SearchResultsList"
    when: windowShown
    width: 400
    height: 600

    PlasmaComponents.TextField { id: field }

    ListModel { id: results }

    function row(name) {
        return { name: name, subtext: "", iconName: "", resultType: "app",
                 sourceIndex: 0, category: "", installSource: "" }
    }

    function make() {
        var c = Qt.createComponent("../../package/contents/ui/views/SearchResultsList.qml")
        verify(c.status === Component.Ready, "SearchResultsList load error: " + c.errorString())
        var cs = Qt.createComponent("../../package/contents/ui/controllers/CellStyle.qml")
        verify(cs.status === Component.Ready, "CellStyle load error: " + cs.errorString())
        var style = cs.createObject(testCase)
        var obj = c.createObject(testCase, { width: 400, height: 600, searchField: field,
                                             model: results, cellStyle: style })
        verify(obj !== null)
        return obj
    }

    // ItemViews apply model changes on the next polish, which is when
    // countChanged fires.
    function settle(list) {
        list.forceLayout()
        waitForPolish(list)
    }

    function cleanup() {
        results.clear()
        field.text = ""
    }

    // The current result's star and menu, from the keyboard (review
    // 2026-12-13, F1-04).
    QtObject {
        id: favoritesStub
        property var toggled: []
        function isFavorite(id) { return false }
        function toggleFavorite(id) { toggled = toggled.concat([id]) }
    }
    SignalSpy { id: menuSpy; signalName: "contextMenuRequested" }

    function test_theCurrentResultsActionsFromTheKeyboard() {
        var list = make()
        list.favoritesManager = favoritesStub
        favoritesStub.toggled = []
        menuSpy.target = list
        menuSpy.clear()
        var r = row("Kate")
        r.storageId = "org.kde.kate.desktop"
        r.desktopFile = "/apps/kate.desktop"
        results.append(r)
        settle(list)
        list.currentIndex = 0
        list.toggleCurrentFavorite()
        compare(favoritesStub.toggled, ["applications:org.kde.kate.desktop"])
        list.openCurrentMenu()
        compare(menuSpy.count, 1)
        compare(menuSpy.signalArguments[0][1], "org.kde.kate.desktop")
        list.destroy()
    }

    // A runner's category is a section title shown as written: markup in it
    // is not read (review 2026-12-13, B4-DS).
    // A finger's tap launches the result and opens no menu: a touch point
    // has no buttons, and the right-button TapHandler took it too.
    SignalSpy { id: launchSpy; signalName: "launched" }
    function test_aTouchTapLaunchesWithoutAMenu() {
        var list = make()
        list.parent = testCase.parent // a window, for the touch events
        var r = row("Kate")
        r.storageId = "org.kde.kate.desktop"
        results.append(r)
        settle(list)
        launchSpy.target = list
        launchSpy.clear()
        menuSpy.target = list
        menuSpy.clear()
        const item = list.itemAtIndex(0)
        const seq = touchEvent(item)
        seq.press(0, item, 20, item.height / 2).commit()
        seq.release(0, item, 20, item.height / 2).commit()
        tryCompare(launchSpy, "count", 1)
        wait(50)
        compare(menuSpy.count, 0, "no menu from a tap")
        list.destroy()
    }

    // A screen reader hears one message per result, not glued fragments
    // (review 2026-12-14, F16-DS).
    function test_aResultsAccessibleNameIsOneMessage() {
        var list = make()
        var r = row("Kate")
        r.isHidden = true
        r.shortcutNumber = 3
        results.append(r)
        settle(list)
        compare(list.itemAtIndex(0).Accessible.name, "Alt+3: Kate (hidden)")
        list.destroy()
    }

    function test_aRunnerCategoryIsText() {
        var list = make()
        const label = list._sectionLabel("plasma:<img src=\"http://x\"/>Calc")
        verify(label.indexOf("<img") < 0, label)
        verify(label.indexOf("Calc") >= 0, label)
        compare(list._sectionLabel("applications"), "Applications")
    }

    function test_lateResultsKeepTheSelection() {
        var list = make()
        field.text = "fire"
        results.append(row("Firefox"))
        settle(list)
        results.append(row("Firewall"))
        settle(list)
        results.append(row("Firejail"))
        settle(list)
        compare(list.currentIndex, 0, "a new query snaps to the top")

        list.currentIndex = 2
        results.append(row("firefox bookmark"))   // a runner result arrives
        settle(list)
        compare(list.currentIndex, 2, "the chosen row stays chosen")
        list.destroy()
    }

    function test_newQuerySnapsToTop() {
        var list = make()
        field.text = "fire"
        results.append(row("Firefox"))
        settle(list)
        results.append(row("Firewall"))
        settle(list)
        list.currentIndex = 1

        field.text = "firew"
        results.clear()
        settle(list)
        results.append(row("Firewall"))
        settle(list)
        compare(list.currentIndex, 0, "a changed query snaps to the best match")
        list.destroy()
    }

    // The hover gate's position cache must not outlive a query: from a
    // stale position, the first pointChanged of rows filling in under a
    // resting cursor would claim the highlight (Enter would launch the row
    // under the mouse, not the best match).
    function test_newQueryResetsTheHoverGate() {
        var list = make()
        var gate = null
        for (let i = 0; i < list.data.length; ++i) {
            if (list.data[i].allows !== undefined)
                gate = list.data[i]
        }
        verify(gate, "the hover gate")
        field.text = "fire"
        results.append(row("Firefox"))
        settle(list)
        gate.lastHoverPos = Qt.point(40, 40)

        field.text = "kate"
        results.clear()
        settle(list)
        results.append(row("Kate"))
        settle(list)
        compare(gate.lastHoverPos.x, -1, "a new query starts the hover gate afresh")
        list.destroy()
    }

    function test_shrinkingListClampsTheSelection() {
        var list = make()
        field.text = "fire"
        results.append(row("Firefox"))
        settle(list)
        results.append(row("Firewall"))
        settle(list)
        results.append(row("Firejail"))
        settle(list)
        list.currentIndex = 2
        results.remove(2)
        settle(list)
        verify(list.currentIndex >= 0 && list.currentIndex < list.count,
               "the selection stays inside the list")
        list.destroy()
    }

    // No results, no current row; results again, the first is current.
    // "No results" waits until the runners are done: a slow one's results
    // would come in under it (review 2026-12-14, F11-GLM).
    function test_noResultsWaitsForTheRunners() {
        results.clear()
        var list = make()
        list.parent = testCase.parent // shown, so `visible` is the item's own
        settle(list)
        field.text = "zz"
        list.runnersBusy = true
        verify(!findChild(list, "noResults").visible, "not while the runners match")
        list.runnersBusy = false
        verify(findChild(list, "noResults").visible)
        field.text = ""
    }

    function test_emptyResultsHaveNoCurrentRow() {
        var list = make()
        field.text = "fire"
        results.append(row("Firefox"))
        settle(list)
        compare(list.currentIndex, 0)
        results.clear()
        settle(list)
        compare(list.currentIndex, -1, "an empty list has no current row")
        field.text = "kate"
        results.append(row("Kate"))
        settle(list)
        compare(list.currentIndex, 0)
        list.destroy()
    }
}
