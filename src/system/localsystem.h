/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include <QString>
#include <QStringList>

/**
 * The installed shells, and how a command is run in one: for t: and the user's
 * own actions.
 */
namespace LocalSystem
{
/** Candidate shells from /etc/shells contents: trimmed, non-empty,
 *  non-comment lines. The caller verifies each path actually exists. */
[[nodiscard]] QStringList parseShells(const QString &contents);

/** @p shell if /etc/shells (its @p shellsContents) lists it, else /bin/sh:
 *  a command runs only in a shell the system admits. */
[[nodiscard]] QString admittedShell(const QString &shell, const QString &shellsContents);

/** The program and arguments that run @p command with @p shell in a
 *  terminal and keep it open: the command in a child shell of its own,
 *  then @p prompt, then `read _`. The command is an argument, never part of
 *  the wrapper's script, so whatever it holds - an unterminated quote, an
 *  `exit`, a trailing "&" or "# comment" - the prompt comes and the
 *  command's output stays to be read (review 2026-12-15, Z2-SO). */
[[nodiscard]] QStringList terminalArgs(const QString &shell, const QString &command, const QString &prompt);
}
