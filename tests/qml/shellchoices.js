// SPDX-FileCopyrightText: 2026 AppGrid Contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// The terminal shell box's choices: the installed shells, and the stored one
// if it is not among them (set by hand, or uninstalled) - the box showed
// "Default" for it while the launcher used it (port of main 2c0c781).
//
// Import as:
//     import "../js/shellchoices.js" as ShellChoices

.pragma library

function choices(installed, stored) {
    const shells = installed || []
    return stored && shells.indexOf(stored) < 0 ? shells.concat([stored]) : shells
}
