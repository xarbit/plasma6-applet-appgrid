/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Coverage for SearchPipeline.qml: a burst of keystrokes filters the grid
    once, and every change goes to the runner service with its prefix mode
    (what that queries, and when, is test_runnerservice's).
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
            function setQuery(text, inPrefix) { queries = queries.concat([text + (inPrefix ? " (prefix)" : "")]) }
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

    // Every change reaches the runners with its own prefix mode. Leaving a
    // prefix ("t:" -> "t"): the text-changed handler runs before the
    // isPrefixMode binding has caught up, so the caller passes the new
    // text's mode and "t" goes out as a search.
    function test_everyChangeGoesToTheRunners() {
        var s = build({ isPrefixMode: true })
        s.setText("t:ls")
        s.setText("t", false)
        s.isPrefixMode = false
        s.setText("")
        compare(s.runner.queries, ["t:ls (prefix)", "t", ""])
    }
}
