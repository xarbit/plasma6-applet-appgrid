/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Whether the search field holds a command for the terminal, and which:
    "t:htop". The one place that knows how such a text looks.
*/

import QtQuick

QtObject {
    // The field's text.
    property string input: ""
    // Commands are switched on (General - Optional Features); off, whatever
    // is typed is searched.
    property bool enabled: true

    readonly property string trigger: "t:"
    readonly property bool active: isCommand(input)
    // What follows the trigger, as typed but for the space around it; empty
    // without a command.
    readonly property string argument: active ? input.substring(trigger.length).trim() : ""

    // For a text before input follows it.
    function isCommand(text) {
        return enabled && text.startsWith(trigger)
    }
}
