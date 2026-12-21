/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Coverage for SearchKeyRouter.qml: the search field's keys reach the
    results, the shown grid or the prefix view, and ask for what they cannot
    do themselves.
*/

import QtQuick
import QtTest

import "../../package/contents/ui/controllers"

TestCase {
    id: testCase
    name: "SearchKeyRouter"

    property var calls: []

    QtObject {
        id: resultsStub
        property int currentIndex: 0
        function choose(row) { currentIndex = row }
        property int count: 3
        function pageUp() { testCase.calls.push("pageUp") }
        function pageDown() { testCase.calls.push("pageDown") }
        function goHome() { testCase.calls.push("home") }
        function goEnd() { testCase.calls.push("end") }
        function toggleCurrentFavorite() { testCase.calls.push("favorite") }
        function openCurrentMenu() { testCase.calls.push("menu") }
    }
    QtObject {
        id: gridStub
        function enterFromSearch() { testCase.calls.push("enter") }
        function enterFromBelow() { testCase.calls.push("enterBelow") }
        function activateCurrent() { testCase.calls.push("activate") }
    }
    QtObject {
        id: filesStub
        function activateFileCurrent() { testCase.calls.push("openFile") }
        function focusContent() { testCase.calls.push("focusContent"); return true }
    }

    Component {
        id: routerComponent
        SearchKeyRouter { results: resultsStub; keyView: gridStub; prefixView: filesStub }
    }

    SignalSpy { id: launchSpy; signalName: "launchResultRequested" }
    SignalSpy { id: runSpy; signalName: "runRequested" }
    SignalSpy { id: revealSpy; signalName: "revealRequested" }

    function make(props) {
        calls = []
        resultsStub.currentIndex = 0
        var r = createTemporaryObject(routerComponent, testCase, props || {})
        launchSpy.target = r; runSpy.target = r; revealSpy.target = r
        launchSpy.clear(); runSpy.clear(); revealSpy.clear()
        return r
    }

    function test_resultsTakeTheKeysWhileShown() {
        var r = make({ resultsShown: true, searching: true })
        r.moveDown()
        compare(resultsStub.currentIndex, 1)
        r.moveUp()
        compare(resultsStub.currentIndex, 0)
        r.moveUp()
        compare(resultsStub.currentIndex, 0, "Up stops at the top")
        r.tab(); r.tab(); r.tab()
        compare(resultsStub.currentIndex, 0, "Tab wraps")
        r.accept()
        compare(launchSpy.signalArguments[0][0], 0)
        r.altNumber(3)
        compare(launchSpy.signalArguments[1][0], 2)
        r.altNumber(4)
        compare(launchSpy.count, 2, "no fourth result")
        r.pageDown(); r.home()
        compare(calls.join(","), "pageDown,home")
    }

    // Ctrl+D and the menu key act on the current result while results show,
    // and on nothing otherwise (review 2026-12-13, F1-04).
    function test_resultActionsFromTheKeyboard() {
        var r = make({ resultsShown: true, searching: true })
        r.toggleFavorite()
        r.openMenu()
        r.resultsShown = false
        r.toggleFavorite()
        r.openMenu()
        compare(calls.join(","), "favorite,menu")
    }

    function test_theGridTakesTheKeysOtherwise() {
        var r = make()
        r.moveDown()
        r.tab()
        r.accept()
        r.pageDown()
        r.altNumber(1)
        compare(calls.join(","), "enter,enter,activate")
        compare(launchSpy.count, 0)
    }

    function test_prefixModes() {
        var r = make({ prefixMode: "terminal", searching: true })
        r.accept()
        compare(runSpy.signalArguments[0][0], true)
        r.prefixMode = "command"
        r.accept()
        compare(runSpy.signalArguments[1][0], false)
        r.prefixMode = "files"
        r.accept()
        r.moveDown()
        compare(calls.join(","), "openFile,focusContent")
        // h:, i:, ?: Enter and Down go into the page (review 2026-12-13,
        // F1-05; they took no keys).
        r.prefixMode = "help"
        r.accept()
        r.moveDown()
        compare(calls.join(","), "openFile,focusContent,focusContent,focusContent")
    }

    // Each key first flushes the search still pending, then routes on its
    // results: here the flush shows the results, so Enter launches one.
    QtObject {
        id: pipelineStub
        property var router: null
        function flush() {
            testCase.calls.push("flush")
            router.resultsShown = true
        }
    }
    function test_keysFlushThePendingSearchFirst() {
        var r = make({ pipeline: pipelineStub, searching: true })
        pipelineStub.router = r
        r.accept()
        compare(calls[0], "flush")
        compare(launchSpy.count, 1, "routed to the results the flush showed")
        calls = []
        r.moveDown(); r.tab(); r.pageDown(); r.altNumber(1)
        compare(calls.filter(c => c === "flush").length, 4)
    }

    function test_compactGridRevealsAndCollapses() {
        var r = make({ collapsible: true, collapsed: true })
        r.moveDown()
        compare(revealSpy.signalArguments[0][0], true)
        compare(calls.length, 0, "the first Down only reveals")
        r.collapsed = false
        r.revealed = true
        r.moveUp()
        compare(revealSpy.signalArguments[1][0], false)
        r.searching = true
        r.moveUp()
        compare(revealSpy.count, 2, "not while searching")
    }

    // The search field below the grid (#221): Up goes into what is above it.
    // The results stay as they are, the best one at the top.
    function test_theFieldBelow() {
        var r = make({ fieldBelow: true })
        r.moveUp()
        compare(calls.join(), "enterBelow")
        r = make({ fieldBelow: true, prefixMode: "files" })
        r.moveUp()
        compare(calls.join(), "focusContent")
        r = make({ fieldBelow: true, resultsShown: true, searching: true })
        r.moveDown()
        compare(resultsStub.currentIndex, 1)
        r.moveUp()
        compare(resultsStub.currentIndex, 0)
        r = make({ fieldBelow: true })
        r.moveDown()
        compare(calls.join(), "", "nothing is below it")
        r.tab()
        compare(calls.join(), "enter", "Tab goes to the first app")
        r = make({ fieldBelow: true, prefixMode: "files" })
        r.moveDown()
        compare(calls.join(), "")
        r = make()
        r.moveUp()
        compare(calls.join(), "", "above the grid Up goes nowhere")
    }
}
