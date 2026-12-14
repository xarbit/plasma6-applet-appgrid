/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Coverage for SearchPipeline.qml: a burst of keystrokes filters the grid
    once, KRunner gets a fresh query's first character at once and the rest
    after the debounce, and no runner query runs with the extra runners off,
    in a prefix mode, or after the field is cleared.
*/

import QtQuick
import QtTest

TestCase {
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
        QtObject { property string queryString: "" }
    }

    function build(props) {
        var c = Qt.createComponent("../../package/contents/ui/controllers/SearchPipeline.qml")
        verify(c.status === Component.Ready, "load error: " + c.errorString())
        var p = props || {}
        p.viewState = viewStateComponent.createObject(null)
        p.runnerSourceModel = runnerComponent.createObject(null)
        return c.createObject(null, p)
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

    function test_runnerLeadingEdgeThenDebounce() {
        var s = build({ useExtraRunners: true, runnerDebounceMs: 30 })
        s.setText("f")
        compare(s.runnerSourceModel.queryString, "f")
        s.setText("fi")
        compare(s.runnerSourceModel.queryString, "f")
        tryCompare(s.runnerSourceModel, "queryString", "fi")
    }

    function test_noRunnerQueryWithRunnersOff() {
        var s = build({ useExtraRunners: false })
        s.setText("fire")
        wait(60)
        compare(s.runnerSourceModel.queryString, "")
    }

    function test_noRunnerQueryInPrefixMode() {
        var s = build({ useExtraRunners: true, isPrefixMode: true })
        s.setText("t:ls")
        wait(80)
        compare(s.runnerSourceModel.queryString, "")
    }

    // Leaving a prefix ("t:" -> "t"): the text-changed handler runs before
    // the isPrefixMode binding on the same text has caught up, so the caller
    // passes the new text's mode and the runners are queried for "t".
    function test_leavingPrefixQueriesTheRunners() {
        var s = build({ useExtraRunners: true, isPrefixMode: true })
        s.setText("t", false)
        compare(s.runnerSourceModel.queryString, "t")
    }

    // The extra-runner setting changed with text in the field (E2-DS).
    function test_togglingTheRunnersFollowsAtOnce() {
        var s = build({ useExtraRunners: true })
        s.setText("fire")
        compare(s.runnerSourceModel.queryString, "fire")
        s.useExtraRunners = false
        compare(s.runnerSourceModel.queryString, "")
        s.useExtraRunners = true
        compare(s.runnerSourceModel.queryString, "fire")
    }

    // A lone space queries no runner (B2-GLM).
    function test_blankQueriesNoRunner() {
        var s = build({ useExtraRunners: true })
        s.setText(" ")
        wait(60)
        compare(s.runnerSourceModel.queryString, "")
    }

    function test_clearingStopsThePendingQuery() {
        var s = build({ useExtraRunners: true, runnerDebounceMs: 30 })
        s.setText("f")
        s.setText("fi")
        s.setText("")
        compare(s.runnerSourceModel.queryString, "")
        wait(60)
        compare(s.runnerSourceModel.queryString, "")
    }
}
