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
    // Rebuilt like the search model: a real reset (QA2). From main.cpp.
    readonly property var rebuilding: rebuildingModel

    function row(name) {
        return { name: name, subtext: "", iconName: "", resultType: "app",
                 sourceIndex: 0, category: "", installSource: "" }
    }

    function make(model) {
        var c = Qt.createComponent("../../package/contents/ui/views/SearchResultsList.qml")
        verify(c.status === Component.Ready, "SearchResultsList load error: " + c.errorString())
        var cs = Qt.createComponent("../../package/contents/ui/controllers/CellStyle.qml")
        verify(cs.status === Component.Ready, "CellStyle load error: " + cs.errorString())
        var style = cs.createObject(testCase)
        var obj = c.createObject(testCase, { width: 400, height: 600, searchField: field,
                                             model: model || results, cellStyle: style })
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
        rebuilding.rebuild([])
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

    // QA 2026-12-14, QA2: starring a result re-ranks it, and the model
    // rebuilds from scratch. The selection stays on the result, not on the
    // row index (the next star or Enter hit the result moved into it).
    function test_aRebuildKeepsTheSelectedResult() {
        var list = make(rebuilding)
        field.text = "browser"
        var db = row("DB Browser"); db.storageId = "sqlitebrowser.desktop"
        var eco = row("Ecosia Browser"); eco.storageId = "ecosia.desktop"
        rebuilding.rebuild([db, eco])
        settle(list)
        list.choose(1) // Ecosia, then starred: it ranks first
        rebuilding.rebuild([eco, db])
        settle(list)
        compare(list.currentIndex, 0, "still Ecosia")
        compare(rebuilding.get(list.currentIndex).storageId, "ecosia.desktop")
        list.destroy()
    }

    // QA 2026-12-14, QA12: the top row the list picked by itself is no
    // choice of the user's. Later results ranking above it leave the
    // selection on the top, not on that result further down.
    function test_theTopPickStaysOnTop() {
        var list = make(rebuilding)
        field.text = "t"
        var a = row("Tab"); a.storageId = "a.desktop"
        var b = row("Tub"); b.storageId = "b.desktop"
        var c = row("T"); c.storageId = "c.desktop"
        rebuilding.rebuild([a, b])
        settle(list)
        compare(list.currentIndex, 0)
        rebuilding.rebuild([c, a, b])
        settle(list)
        compare(list.currentIndex, 0, "still the top")
        // Starring the top result is a choice: it stays on that result.
        list.favoritesManager = favoritesStub
        list.toggleCurrentFavorite()
        rebuilding.rebuild([a, c, b])
        settle(list)
        compare(rebuilding.get(list.currentIndex).storageId, "c.desktop", "the starred one")
        list.destroy()
    }

    // QA 2026-12-14, QA12: a row the list took by itself - here the view
    // keeping an index - is no choice of the user's. The selection does not
    // follow that app through the rebuilds (it jumped to one app, far down,
    // whenever the first letter matched it).
    function test_aRowTheListTookIsNotFollowed() {
        var list = make(rebuilding)
        var rows = ["A", "B", "C", "D"].map(n => { var r = row(n); r.storageId = n + ".desktop"; return r })
        field.text = "t"
        rebuilding.rebuild(rows)
        settle(list)
        list.currentIndex = 1 // not choose(): the view's own doing
        rebuilding.rebuild([rows[2], rows[3], rows[0], rows[1]])
        settle(list)
        verify(list.currentIndex !== 3, "not following B down")
        list.choose(1) // the user picks D
        rebuilding.rebuild(rows)
        settle(list)
        compare(rebuilding.get(list.currentIndex).storageId, "D.desktop", "the user's pick is followed")
        rebuilding.rebuild([rows[3], rows[0], rows[1], rows[2]])
        settle(list)
        compare(rebuilding.get(list.currentIndex).storageId, "D.desktop", "and again")
        list.destroy()
    }

    // A runner result has no storage id: its name and category say which.
    function test_aRebuildKeepsTheSelectedRunnerResult() {
        var list = make(rebuilding)
        field.text = "2+2"
        var calc = row("4"); calc.category = "Calculator"
        var file = row("2+2.txt"); file.category = "Files"
        rebuilding.rebuild([file, calc])
        settle(list)
        list.choose(1)
        rebuilding.rebuild([calc, file])
        settle(list)
        compare(list.currentIndex, 0)
        list.destroy()
    }

    // The selected result is gone after the rebuild: the list's own rule
    // holds, and no other result is picked for the user.
    function test_aRebuildWithoutTheResultKeepsTheIndex() {
        var list = make(rebuilding)
        field.text = "browser"
        var a = row("A"); a.storageId = "a.desktop"
        var b = row("B"); b.storageId = "b.desktop"
        var c = row("C"); c.storageId = "c.desktop"
        rebuilding.rebuild([a, b])
        settle(list)
        list.choose(1)
        rebuilding.rebuild([c, a])
        settle(list)
        compare(list.currentIndex, 1)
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
        // The one search rule (SearchText): blank is no search, and the
        // message quotes the text without its outer spaces (R1-DS (Z)).
        field.text = "  zz "
        compare(findChild(list, "noResults").text, "No results for \"zz\"")
        field.text = "   "
        verify(!findChild(list, "noResults").visible, "blank is no search")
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
