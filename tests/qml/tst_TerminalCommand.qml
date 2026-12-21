/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    TerminalCommand.qml: what is a command for the terminal, and which.
*/

import QtQuick
import QtTest

import "../../package/contents/ui/controllers"

TestCase {
    id: testCase
    name: "TerminalCommand"

    Component { id: commandComponent; TerminalCommand {} }

    function test_whatIsACommand_data() {
        return [
            { tag: "a command", input: "t:htop", active: true, argument: "htop" },
            { tag: "space around it", input: "t:  htop ", active: true, argument: "htop" },
            { tag: "as it was typed", input: "t:ls -la | grep x?:y", active: true, argument: "ls -la | grep x?:y" },
            { tag: "nothing yet", input: "t:", active: true, argument: "" },
            { tag: "a search", input: "firefox", active: false, argument: "" },
            { tag: "not at the start", input: "at:home", active: false, argument: "" },
            { tag: "empty", input: "", active: false, argument: "" },
            // Commands of their own before 2.0, searched as any text now: the
            // settings have the hidden apps and the system information,
            // KRunner's plugins paths and commands.
            { tag: "i:", input: "i:", active: false, argument: "" },
            { tag: "h:", input: "h:", active: false, argument: "" },
            { tag: ":", input: ":reboot", active: false, argument: "" },
            { tag: "/", input: "/usr/bin", active: false, argument: "" },
            { tag: "~/", input: "~/Documents", active: false, argument: "" },
            { tag: "?", input: "?", active: false, argument: "" },
        ]
    }
    function test_whatIsACommand(data) {
        const command = createTemporaryObject(commandComponent, testCase, { input: data.input })
        compare(command.active, data.active)
        compare(command.argument, data.argument)
        // Switched off, none is one.
        command.enabled = false
        verify(!command.active && command.argument === "")
        verify(!command.isCommand("t:htop"))
    }

    function test_itFollowsTheField() {
        const command = createTemporaryObject(commandComponent, testCase, { input: "fire" })
        verify(!command.active)
        // Asked of a text before the field's binding has it.
        verify(command.isCommand("t:x"))
        command.input = "t:x"
        verify(command.active)
    }
}
