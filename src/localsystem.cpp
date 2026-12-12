/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "localsystem.h"

#include <algorithm>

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

QString terminalScript(const QString &command)
{
    return command + QStringLiteral("\necho; printf '%s\\n' \"$1\"; read _");
}

QString expandTilde(const QString &path)
{
    if (path.startsWith(QLatin1Char('~'))) {
        return QDir::homePath() + path.mid(1);
    }
    return path;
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
        item[QStringLiteral("path")] = QString(base + name);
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

QVariantList listDirectoryAt(const QString &path)
{
    const QString expanded = expandTilde(path);
    ListingTarget target{expanded, QString()};
    if (!QDir(expanded).exists()) {
        target = parentListingTarget(expanded);
        if (!QDir(target.dir).exists()) {
            return {};
        }
    }
    QList<ListingEntry> entries;
    const auto infos = QDir(target.dir).entryInfoList(QDir::AllEntries | QDir::NoDotAndDotDot);
    for (const auto &info : infos) {
        entries.append({info.fileName(), info.isDir()});
    }
    return shapeListing(entries, target.dir, target.filter);
}
}
