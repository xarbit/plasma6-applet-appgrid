/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "system/localsystem.h"

namespace LocalSystem
{
QStringList parseShells(const QString &contents)
{
    QStringList shells;
    const auto lines = contents.split(QLatin1Char('\n'));
    for (const auto &raw : lines) {
        const QString line = raw.trimmed();
        if (!line.isEmpty() && !line.startsWith(QLatin1Char('#'))) {
            shells.append(line);
        }
    }
    return shells;
}

QString admittedShell(const QString &shell, const QString &shellsContents)
{
    if (!shell.isEmpty() && parseShells(shellsContents).contains(shell)) {
        return shell;
    }
    return QStringLiteral("/bin/sh");
}

QStringList terminalArgs(const QString &shell, const QString &command, const QString &prompt)
{
    // $0 the shell (the child runs as it), $1 the prompt, $2 the command.
    const QString wrapper = QStringLiteral("\"$0\" -c \"$2\"; echo; printf '%s\\n' \"$1\"; read _");
    return {shell, QStringLiteral("-c"), wrapper, shell, prompt, command};
}
}
