/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Coverage for SearchPipeline.qml: a burst of keystrokes filters the grid
    once, and every change goes to the runner service, and whether it is a
    command (what that queries, and when, is test_runnerservice's).
*/

import QtQuick
import QtTest

TestCase {
    id: testCase
    name: "SearchPipeline"

    Component {
        id: viewStateComponent
        QtObject {
            property var applied: []
            // The view state's own copy, which ViewState.reset() clears.
            property string searchText: ""
            function setSearchText(text) { applied.push(text); searchText = text }
        }
    }
    Component {
        id: runnerComponent
        QtObject {
            property var queries: []
            property int flushed: 0
            function flush() { flushed++ }
            function setQuery(text, isCommand) { queries = queries.concat([text + (isCommand ? " (prefix)" : "")]) }
        }
    }

    function build(props) {
        var c = Qt.createComponent("../../package/contents/ui/controllers/SearchPipeline.qml")
        verify(c.status === Component.Ready, "load error: " + c.errorString())
        var p = props || {}
        // Gone with the test: a deferred pass of one test fired in the next
        // (review 2026-12-14 second round, E8-DS).
        p.viewState = createTemporaryObject(viewStateComponent, testCase)
        p.runner = createTemporaryObject(runnerComponent, testCase)
        return createTemporaryObject(c, testCase, p)
    }

    function test_burstFiltersTheGridOnce() {
        var s = build()
        s.setText("f")
        s.setText("fi")
        s.setText("fir")
        compare(s.viewState.applied.length, 0)
        tryCompare(s.viewState.applied, "length", 1)
        compare(s.viewState.applied[0], "fir")
    }

    // flush() applies what is pending once; the deferred pass then does
    // nothing, and a later flush - even after the view state was reset
    // behind the pipeline's back - does not apply the old text again.
    function test_flushAppliesPendingTextOnce() {
        var s = build()
        s.setText("kate")
        s.flush()
        compare(s.viewState.applied, ["kate"])
        wait(20)
        compare(s.viewState.applied, ["kate"])
        s.viewState.searchText = "" // a reset behind the pipeline's back (E8-GLM)
        s.flush()
        compare(s.viewState.applied, ["kate"])
    }

    // flush() brings the results up to date too, so Enter reads this
    // search's top result (review 2026-12-14, E9-GLM: no stub had sync()).
    function test_flushSyncsTheResults() {
        var synced = 0
        var s = build({ searchModel: ({ sync: function() { synced++ } }) })
        s.setText("kate")
        s.flush()
        compare(synced, 1)
    }

    // ... and sends the runners the query their debounce still holds, before
    // the results are read (review 2026-12-22, B6).
    function test_flushSendsTheRunnersTheQuery() {
        var flushedAtSync = -1
        var s = null
        s = build({ searchModel: ({ sync: function() { flushedAtSync = s.runner.flushed } }) })
        s.setText("kate")
        s.flush()
        compare(flushedAtSync, 1, "the runners' query out before the results are read")
    }

    // Every change reaches the runners as what it is. Leaving a
    // prefix ("t:" -> "t"): the text-changed handler runs before the
    // isCommand binding has caught up, so the caller passes the new
    // text's mode and "t" goes out as a search.
    function test_everyChangeGoesToTheRunners() {
        var s = build({ isCommand: true })
        s.setText("t:ls")
        s.setText("t", false)
        s.isCommand = false
        s.setText("")
        compare(s.runner.queries, ["t:ls (prefix)", "t", ""])
    }
}
