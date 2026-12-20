/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "system/localsystem.h"

#include <algorithm>

#include <KShell>

#include <QDir>
#include <QFileInfo>
#include <QMimeDatabase>
#include <QVariantMap>

namespace
{
// Cap the prefix-mode file browser listing so a huge directory can't stall the
// completion popup; the user narrows with the filter rather than scrolling.
constexpr int kMaxDirectoryEntries = 200;
}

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

QString expandTilde(const QString &path)
{
    // ~ and ~user, per POSIX; "~foo" for no user foo stays as typed (review
    // 2026-12-13, D9-GLM: the hand-rolled version made it "<home>foo").
    // tildeExpand() answers an unknown user with nothing.
    const QString expanded = KShell::tildeExpand(path);
    return expanded.isEmpty() ? path : expanded;
}

QVariantList shapeListing(const QList<ListingEntry> &entries, const QString &dir, const QString &filter)
{
    QList<ListingEntry> kept;
    for (const auto &entry : entries) {
        if (entry.name.isEmpty() || entry.name.startsWith(QLatin1Char('.'))) {
            continue; // ".", "..", dot-files; ".." is added below
        }
        if (!filter.isEmpty() && !entry.name.contains(filter, Qt::CaseInsensitive)) {
            continue;
        }
        kept.append(entry);
    }
    std::sort(kept.begin(), kept.end(), [](const ListingEntry &a, const ListingEntry &b) {
        if (a.isDir != b.isDir) {
            return a.isDir;
        }
        return a.name.compare(b.name, Qt::CaseInsensitive) < 0;
    });

    const QString base = dir.endsWith(QLatin1Char('/')) ? dir : QString(dir + QLatin1Char('/'));
    QVariantList result;
    auto append = [&](const QString &name, bool isDir, const QString &icon) {
        QVariantMap item;
        item[QStringLiteral("name")] = name;
        // Clean: ".." from /home/u is /home, not /home/u/.. - the path
        // goes into the search field, and kept growing (review 2026-12-13,
        // F20-GLM).
        item[QStringLiteral("path")] = QDir::cleanPath(base + name);
        item[QStringLiteral("isDir")] = isDir;
        item[QStringLiteral("icon")] = icon;
        result.append(item);
    };

    if (QDir(dir).absolutePath() != QDir::rootPath() && filter.isEmpty()) {
        append(QStringLiteral(".."), true, QStringLiteral("folder"));
    }
    const QMimeDatabase mimeDb;
    for (qsizetype i = 0; i < kept.size() && i < kMaxDirectoryEntries; ++i) {
        const auto &entry = kept.at(i);
        // MatchExtension: decide by name only, never open the file.
        append(entry.name, entry.isDir, entry.isDir ? QStringLiteral("folder") : mimeDb.mimeTypeForFile(entry.name, QMimeDatabase::MatchExtension).iconName());
    }
    return result;
}

ListingTarget parentListingTarget(const QString &expandedPath)
{
    const QFileInfo fi(expandedPath);
    return {fi.path(), fi.fileName()};
}
}
