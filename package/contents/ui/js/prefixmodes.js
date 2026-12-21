/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Single source of truth for search-bar prefix modes: the mode identifiers,
    their trigger prefixes, and the pure classification logic. PrefixDetector
    wraps this; the prefix views compare against these constants instead of
    re-typing the mode strings.
*/

.pragma library

var TERMINAL = "terminal"
var HELP     = "help"
var NONE     = ""

// The trigger prefixes: what modeFor matches and the ? help lists, one
// table (review 2026-12-15, F20-SO). No prefix starts another, so the
// order does not decide a match.
var PREFIX = {
    TERMINAL: "t:",
    HELP:     "?",
}
var TRIGGERS = [
    { prefix: PREFIX.TERMINAL, mode: TERMINAL },
    { prefix: PREFIX.HELP,     mode: HELP },
]

// Classify raw search input into one of the mode constants above (or NONE).
function modeFor(input) {
    const trigger = TRIGGERS.find(t => input.startsWith(t.prefix))
    return trigger ? trigger.mode : NONE
}

// What follows the trigger, trimmed: a command for the terminal; the help has
// no argument.
function argumentFor(input, mode) {
    if (mode === TERMINAL) return input.substring(PREFIX.TERMINAL.length).trim()
    return ""
}
