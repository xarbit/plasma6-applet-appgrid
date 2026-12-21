/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Coverage for prefixmodes.js — the search-bar prefix classifier and its
    argument extractor. The triggers (t:/i:/h:/?///~//:) are user-facing and
    the prefix views compare against these mode constants, so the mapping and
    the per-mode argument trimming are pinned here.
*/

import QtQuick
import QtTest
import "../../package/contents/ui/js/prefixmodes.js" as PrefixModes

TestCase {
    id: testCase
    name: "PrefixModes"

    // --- modeFor: each trigger maps to its mode ---

    function test_modeForTerminal() {
        compare(PrefixModes.modeFor("t:htop"), PrefixModes.TERMINAL)
    }

    function test_modeForHelp() {
        compare(PrefixModes.modeFor("?"), PrefixModes.HELP)
        compare(PrefixModes.modeFor("?anything"), PrefixModes.HELP)
    }

    // Once commands of their own, searched as any text since 2.0: the settings
    // have the hidden apps and the system information, KRunner's plugins
    // paths and commands.
    function test_modeForNoneOnFormerTriggers() {
        for (const text of ["i:", "h:", ":reboot", "/", "/usr/bin", "~/Documents"])
            compare(PrefixModes.modeFor(text), PrefixModes.NONE, text)
    }

    function test_modeForNoneOnPlainText() {
        compare(PrefixModes.modeFor("firefox"), PrefixModes.NONE)
    }

    function test_modeForNoneOnEmpty() {
        compare(PrefixModes.modeFor(""), PrefixModes.NONE)
    }

    // Help only triggers on a leading '?'; embedded '?' classifies as plain.
    function test_modeForEmbeddedQuestionMarkIsNone() {
        compare(PrefixModes.modeFor("foo?bar"), PrefixModes.NONE)
    }

    // --- argumentFor: strip the trigger, trim, only for arg-carrying modes ---

    function test_argumentForTerminalStripsAndTrims() {
        compare(PrefixModes.argumentFor("t:  htop ", PrefixModes.TERMINAL), "htop")
    }

    function test_argumentForArgumentlessModesEmpty() {
        compare(PrefixModes.argumentFor("?help", PrefixModes.HELP), "")
        compare(PrefixModes.argumentFor("plain", PrefixModes.NONE), "")
    }

    function test_argumentForEmptyAfterTrigger() {
        compare(PrefixModes.argumentFor("t:", PrefixModes.TERMINAL), "")
    }

    // Everything after the trigger is preserved verbatim (only trimmed): a
    // pipe, an embedded '?' or ':' must not re-classify or get mangled.
    function test_argumentKeepsPipesAndTheRest() {
        compare(PrefixModes.argumentFor("t:ls -la | grep x?:y", PrefixModes.TERMINAL), "ls -la | grep x?:y")
    }

    // The ? help lists every trigger, and each row's example is one the
    // search reads as that row's mode (review 2026-12-15, F20-SO).
    function test_theHelpListsEveryTrigger() {
        const c = Qt.createComponent("../../package/contents/ui/prefix/PrefixHelpView.qml")
        verify(c.status === Component.Ready, c.errorString())
        const view = createTemporaryObject(c, testCase, { showScrollbars: false })
        const rows = findChild(view, "helpEntries").model.filter(r => !r.section)
        compare(rows.map(r => r.prefix).sort(), PrefixModes.TRIGGERS.map(t => t.prefix).sort())
        for (const r of rows) {
            const mode = PrefixModes.TRIGGERS.find(t => t.prefix === r.prefix).mode
            compare(PrefixModes.modeFor(r.prefix + (r.example || "")), mode, r.prefix)
        }
    }
}
