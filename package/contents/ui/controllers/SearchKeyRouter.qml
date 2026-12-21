/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Where the keys pressed in the search field go. The field keeps focus while
    the user types, so Enter, the arrows, Tab and the paging keys act on what
    is shown below it: the search results, the shown grid, or run a
    command. Pure routing — what it cannot do itself (launch a result, run a
    command, collapse the compact grid) it asks for with a signal.
*/

import QtQuick

import "../js/searchresultnav.js" as SearchResultNav

QtObject {
    id: router

    // The search results (SearchResultsList): currentIndex, count and its
    // paging functions.
    property var results: null
    // The shown grid, with enterFromSearch() / enterFromBelow() /
    // activateCurrent(), or null.
    property var keyView: null
    // The search field stands below the grid (#221): Up enters it, Down does
    // nothing (reviews of 2026-12-21).
    property bool fieldBelow: false
    // The field holds a command for the terminal (t:).
    property bool isCommand: false
    // The results list is shown (searching, no command).
    property bool resultsShown: false
    property bool searching: false
    // Compact mode: whether the grid may collapse under the field, whether it
    // is collapsed now, and whether the user revealed it.
    property bool collapsible: false
    property bool collapsed: false
    property bool revealed: false

    // The SearchPipeline: each key first flushes the search still pending, so
    // it acts on the results of what was typed.
    property var pipeline: null

    signal launchResultRequested(int index)
    // The t: command, to run in the terminal.
    signal runRequested()
    signal revealRequested(bool revealed)

    function _flush() {
        if (pipeline)
            pipeline.flush()
    }

    function accept() {
        _flush()
        if (isCommand) {
            runRequested()
        } else if (resultsShown) {
            if (results && results.count > 0)
                launchResultRequested(Math.max(0, results.currentIndex))
        } else if (keyView) {
            keyView.activateCurrent()
        }
    }

    function moveDown() {
        _flush()
        // Nothing is below a field at the bottom; Up and Tab go in.
        if (fieldBelow && !resultsShown)
            return
        if (collapsed) {
            // The first Down reveals the compact grid, keeping focus here; the
            // next one moves into it.
            revealRequested(true)
        } else {
            _step(1, false)
        }
    }

    function moveUp() {
        _flush()
        if (resultsShown)
            _step(-1, false)
        else if (collapsible && revealed && !searching)
            revealRequested(false)
        else if (!isCommand && fieldBelow && keyView)
            keyView.enterFromBelow()
    }

    function tab() { _flush(); _step(1, true) }

    function pageUp() { _flush(); if (resultsShown && results) results.pageUp() }
    function pageDown() { _flush(); if (resultsShown && results) results.pageDown() }
    function home() { _flush(); if (resultsShown && results) results.goHome() }
    function end() { _flush(); if (resultsShown && results) results.goEnd() }

    // Ctrl+D and the menu key act on the current search result, as Ctrl+D
    // and the context menu do on a grid cell (F1-04).
    function toggleFavorite() {
        _flush()
        if (resultsShown && results)
            results.toggleCurrentFavorite()
    }
    function openMenu() {
        _flush()
        if (resultsShown && results)
            results.openCurrentMenu()
    }

    // Alt+1..9 launches that search result.
    function altNumber(number) {
        _flush()
        if (resultsShown && results && number >= 1 && number <= results.count)
            launchResultRequested(number - 1)
    }

    // A command has nothing to walk through.
    function _step(step, wrap) {
        if (isCommand)
            return
        if (resultsShown) {
            if (!results)
                return
            const next = SearchResultNav.nextIndex(results.currentIndex, results.count, step, wrap)
            if (next !== results.currentIndex)
                results.choose(next) // a choice the list follows (QA12)
        } else if (keyView) {
            keyView.enterFromSearch()
        }
    }
}
