/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Takes the search field's text to the two searches behind it, without
    ever blocking the field:

    - the app grid filter and ranking (the view state's search text) runs
      once per event-loop turn, so a burst of keystrokes filters once;
    - KRunner (which runs every enabled runner in-process) gets the first
      character of a fresh query at once, so results start landing, and
      further keystrokes after a short trailing debounce. It only runs with
      the extra runners on and outside prefix modes.
*/

import QtQuick

QtObject {
    id: pipeline

    // --- Inputs ---

    property var viewState: null
    // The KRunner results model (its queryString drives the runners).
    property var runnerSourceModel: null
    // The search results (UnifiedSearchModel): flush() brings them up to date.
    property var searchModel: null
    // "Use extra runners" (cfg.useExtraRunners).
    property bool useExtraRunners: false
    // Toggled in the settings while text is in the field: the runner half
    // follows now, not on the next keystroke (review 2026-12-13, E2-DS).
    onUseExtraRunnersChanged: {
        _runnerDebounce.stop()
        _applyToRunner()
    }
    property bool isPrefixMode: false

    // Short enough to feel live, long enough to collapse a fast-typed query
    // into a single runner query.
    property int runnerDebounceMs: 50

    // The latest field text.
    property string text: ""

    // inPrefix: the prefix mode of newText. Pass it from a text-changed
    // handler, where the isPrefixMode binding still holds the previous text's
    // mode; leaving a prefix ("t:" -> "t") would otherwise skip the runners.
    function setText(newText, inPrefix) {
        text = newText
        _textInPrefix = inPrefix === undefined ? isPrefixMode : inPrefix
        _gridPending = true
        Qt.callLater(_applyToGrid)

        if (_runnerSearching()) {
            // Leading edge: KRunner still idle → fire now; later keystrokes
            // ride the trailing debounce.
            if (runnerSourceModel && runnerSourceModel.queryString.length === 0) {
                _runnerDebounce.stop()
                _applyToRunner()
            } else {
                _runnerDebounce.restart()
            }
        } else if (runnerSourceModel) {
            _runnerDebounce.stop()
            runnerSourceModel.queryString = ""
        }
    }

    // Filter the grid with the latest text now, if that is still pending. A
    // key that acts on the results (Enter, Down, …) can arrive in the same
    // batch of input events as the last keystroke, before the deferred pass;
    // it calls this first so it acts on the results of what was typed.
    function flush() {
        _applyToGrid()
        // The results take the change in now, so what is read next - the top
        // result Enter launches - is this search's (UnifiedSearchModel resets
        // on the next pass otherwise; review 2026-12-13, B1-DS).
        if (searchModel && searchModel.sync)
            searchModel.sync()
    }

    // Typed text the grid has not been filtered with yet. Its own flag, not a
    // comparison with the view state's copy: a ViewState.reset() clears that
    // copy behind the pipeline's back, and flush() then re-applied the old
    // text unless the field happened to be cleared first.
    property bool _gridPending: false

    // The prefix mode of `text`, fixed when setText() stores it.
    property bool _textInPrefix: false

    function _runnerSearching() {
        return text.trim().length > 0 && !_textInPrefix && useExtraRunners
    }

    function _applyToGrid() {
        if (!_gridPending || !viewState)
            return
        _gridPending = false
        viewState.setSearchText(text)
    }

    function _applyToRunner() {
        if (runnerSourceModel)
            runnerSourceModel.queryString = _runnerSearching() ? text : ""
    }

    property Timer _runnerDebounce: Timer {
        interval: pipeline.runnerDebounceMs
        onTriggered: pipeline._applyToRunner()
    }
}
