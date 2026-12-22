/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Takes the search field's text to the two searches behind it, without
    ever blocking the field:

    - the app grid filter and ranking (the view state's search text) runs
      once per event-loop turn, so a burst of keystrokes filters once;
    - KRunner gets every change too; RunnerService decides what it queries
      and when (a fresh query at once, then a short debounce; nothing with
      the extra runners off or a command).
*/

import QtQuick

QtObject {
    id: pipeline

    // --- Inputs ---

    property var viewState: null
    // The RunnerService: it owns the runner query.
    property var runner: null
    // The search results (UnifiedSearchModel): flush() brings them up to date.
    property var searchModel: null
    property bool isCommand: false

    // The latest field text.
    property string text: ""

    // @p itIs: newText is a command. Pass it from a text-changed handler,
    // where the isCommand binding still holds the previous text's
    // answer; leaving one ("t:" -> "t") would otherwise skip the runners.
    function setText(newText, itIs) {
        text = newText
        _textIsCommand = itIs === undefined ? isCommand : itIs
        _gridPending = true
        Qt.callLater(_applyToGrid)
        if (runner)
            runner.setQuery(newText, _textIsCommand)
    }

    // Filter the grid with the latest text now, if that is still pending. A
    // key that acts on the results (Enter, Down, …) can arrive in the same
    // batch of input events as the last keystroke, before the deferred pass;
    // it calls this first so it acts on the results of what was typed.
    function flush() {
        _applyToGrid()
        // The runners' query too, if the debounce still holds it: Enter ran
        // the last query's top result otherwise (review 2026-12-22, B6).
        if (runner && runner.flush)
            runner.flush()
        // The results take the change in now, so what is read next - the top
        // result Enter launches - is this search's (UnifiedSearchModel does so
        // on the next pass otherwise; review 2026-12-13, B1-DS).
        if (searchModel && searchModel.sync)
            searchModel.sync()
    }

    // Typed text the grid has not been filtered with yet. Its own flag, not a
    // comparison with the view state's copy: a ViewState.reset() clears that
    // copy behind the pipeline's back, and flush() then re-applied the old
    // text unless the field happened to be cleared first.
    property bool _gridPending: false

    // Whether `text` is a command, fixed when setText() stores it.
    property bool _textIsCommand: false

    function _applyToGrid() {
        if (!_gridPending || !viewState)
            return
        _gridPending = false
        viewState.setSearchText(text)
    }
}
