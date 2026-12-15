/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    The shell box lists a stored shell the system does not (port of main
    2c0c781).
*/

import QtQuick
import QtTest

import "shellchoices.js" as ShellChoices

TestCase {
    name: "ShellChoices"

    function test_anUnlistedStoredShellIsListed() {
        compare(ShellChoices.choices(["/bin/bash"], "/opt/fish/bin/fish"), ["/bin/bash", "/opt/fish/bin/fish"])
        compare(ShellChoices.choices(["/bin/bash"], "/bin/bash"), ["/bin/bash"])
        compare(ShellChoices.choices(["/bin/bash"], ""), ["/bin/bash"])
        compare(ShellChoices.choices(null, "/bin/zsh"), ["/bin/zsh"])
    }
}
