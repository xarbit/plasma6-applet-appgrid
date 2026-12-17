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
var COMMAND  = "command"
var FILES    = "files"
var INFO     = "info"
var HIDDEN   = "hidden"
var HELP     = "help"
var NONE     = ""

// The trigger prefixes: what modeFor matches and the ? help lists, one
// table (review 2026-12-15, F20-SO). No prefix starts another, so the
// order does not decide a match.
var PREFIX = {
    TERMINAL: "t:",
    COMMAND:  ":",
    FILES:    "/",
    HOME:     "~/",
    INFO:     "i:",
    HIDDEN:   "h:",
    HELP:     "?",
}
var TRIGGERS = [
    { prefix: PREFIX.TERMINAL, mode: TERMINAL },
    { prefix: PREFIX.COMMAND,  mode: COMMAND },
    { prefix: PREFIX.FILES,    mode: FILES },
    { prefix: PREFIX.HOME,     mode: FILES },
    { prefix: PREFIX.INFO,     mode: INFO },
    { prefix: PREFIX.HIDDEN,   mode: HIDDEN },
    { prefix: PREFIX.HELP,     mode: HELP },
]

// Classify raw search input into one of the mode constants above (or NONE).
function modeFor(input) {
    const trigger = TRIGGERS.find(t => input.startsWith(t.prefix))
    return trigger ? trigger.mode : NONE
}

// Strip the trigger prefix and return the trimmed argument for the modes that
// carry one (terminal/command/files); the rest have no argument.
function argumentFor(input, mode) {
    if (mode === TERMINAL) return input.substring(PREFIX.TERMINAL.length).trim()
    if (mode === COMMAND)  return input.substring(PREFIX.COMMAND.length).trim()
    if (mode === FILES)    return input.trim()
    return ""
}
