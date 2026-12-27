/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "pluginhelpers.h"

#include <algorithm>

#include <KConfigGroup>
#include <KSharedConfig>
#include <KShell>

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QList>
#include <QMimeDatabase>
#include <QSet>
#include <QStandardPaths>
#include <QUrl>
#include <QVariantMap>

namespace PluginHelpers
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

QString parseOsPrettyName(const QString &contents)
{
    const auto lines = contents.split(QLatin1Char('\n'));
    for (const auto &raw : lines) {
        // Trim so a stray CR from CRLF endings doesn't break the quote-strip
        // below (PRETTY_NAME="…\r" wouldn't endsWith('"') and the value
        // would leak through with a trailing carriage return).
        const QString line = raw.trimmed();
        if (line.startsWith(QLatin1String("PRETTY_NAME="))) {
            QString val = line.mid(12);
            if (val.startsWith(QLatin1Char('"')) && val.endsWith(QLatin1Char('"'))) {
                val = val.mid(1, val.length() - 2);
            }
            return val;
        }
    }
    return {};
}

QString terminalCommandLine(const QString &shell, const QString &command)
{
    // The command is an argument the wrapper runs in a child shell ($0 the
    // shell, $1 the command), never part of the wrapper's own script: an
    // unterminated quote or an exit in it ended the wrapper, the terminal
    // closed before the prompt and its message went with it (review
    // 2026-12-15, Z2-SO).
    const QString wrapper = QStringLiteral("\"$0\" -c \"$1\"; echo; echo \"[Press Enter to close]\"; read _");
    return KShell::joinArgs({shell, QStringLiteral("-c"), wrapper, shell, command});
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
    constexpr int kMaxEntries = 200;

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
    for (qsizetype i = 0; i < kept.size() && i < kMaxEntries; ++i) {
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

namespace
{
// Invoke @p fn(key, value) for every "key=value" line inside @p sectionHeader
// (e.g. "[Default Applications]") of an INI-style file's @p contents. Section
// headers, comments and keyless lines are skipped. Shared by the mimeapps and
// kdeglobals parsers so the section/comment handling lives in one place.
template<typename Fn>
void forEachIniEntry(const QString &contents, const QLatin1String &sectionHeader, Fn &&fn)
{
    bool inSection = false;
    const auto lines = contents.split(QLatin1Char('\n'));
    for (const auto &raw : lines) {
        const QString line = raw.trimmed();
        if (line.startsWith(QLatin1Char('['))) {
            inSection = (line == sectionHeader);
            continue;
        }
        if (!inSection || line.isEmpty() || line.startsWith(QLatin1Char('#'))) {
            continue;
        }
        const int eq = line.indexOf(QLatin1Char('='));
        if (eq <= 0) { // no '=' or empty key
            continue;
        }
        fn(line.left(eq).trimmed(), line.mid(eq + 1).trimmed());
    }
}

// Every mimeapps.list the XDG mime-apps spec names, in its precedence order:
// $XDG_CONFIG_HOME, $XDG_CONFIG_DIRS, then $XDG_DATA_HOME/applications and
// $XDG_DATA_DIRS/applications, each with the desktop-specific
// kde-mimeapps.list first. plasma-desktop ships its defaults as
// /usr/share/applications/kde-mimeapps.list. The callers merge them as a set.
QStringList mimeAppsListPaths()
{
    static const QStringList names = {QStringLiteral("kde-mimeapps.list"), QStringLiteral("mimeapps.list")};
    QStringList paths;
    for (const auto &dir : QStandardPaths::standardLocations(QStandardPaths::GenericConfigLocation)) {
        for (const auto &name : names) {
            paths << dir + QLatin1Char('/') + name;
        }
    }
    for (const auto &dir : QStandardPaths::standardLocations(QStandardPaths::GenericDataLocation)) {
        for (const auto &name : names) {
            paths << dir + QStringLiteral("/applications/") + name;
        }
    }
    return paths;
}

}

QStringList mimeAppsDefaults(const QStringList &contentsInPrecedence, const std::function<bool(const QString &)> &installed)
{
    // As the XDG mime-apps spec looks a default up: the first installed entry
    // of a type's ';'-separated list, in the most important file that names
    // one; none, and a later file is asked.
    QSet<QString> types;
    QSet<QString> result;
    for (const QString &contents : contentsInPrecedence) {
        forEachIniEntry(contents, QLatin1String("[Default Applications]"), [&types, &result, &installed](const QString &type, const QString &value) {
            if (types.contains(type)) {
                return;
            }
            const auto ids = value.split(QLatin1Char(';'), Qt::SkipEmptyParts);
            for (const QString &raw : ids) {
                const QString id = raw.trimmed();
                if (!id.isEmpty() && (!installed || installed(id))) {
                    result.insert(id);
                    types.insert(type);
                    return;
                }
            }
        });
    }
    return QStringList(result.cbegin(), result.cend());
}

QStringList loadMimeAppsDefaults(const std::function<bool(const QString &)> &installed)
{
    QStringList contents;
    for (const auto &path : mimeAppsListPaths()) {
        QFile f(path);
        if (f.open(QIODevice::ReadOnly | QIODevice::Text)) {
            contents.append(QString::fromUtf8(f.readAll()));
        }
    }
    return mimeAppsDefaults(contents, installed);
}

QString desktopPathFromRunnerUrls(const QVariant &urlsData)
{
    const auto urls = urlsData.value<QList<QUrl>>();
    for (const auto &url : urls) {
        const auto path = url.toLocalFile();
        if (path.endsWith(QLatin1String(".desktop"))) {
            return path;
        }
    }
    return {};
}

QString desktopFileId(const QString &path)
{
    // Below one of the session's applications directories, the deepest that
    // holds it. A file elsewhere - in a folder merely named "applications",
    // or anywhere by its basename - was taken for an installed app: dropped
    // as a duplicate of one, or Enter launched that app (port of main
    // 2dc87249, review 2026-12-27 B2-DS).
    QString below;
    const QStringList dirs = QStandardPaths::standardLocations(QStandardPaths::ApplicationsLocation);
    for (const QString &dir : dirs) {
        const QString prefix = dir.endsWith(QLatin1Char('/')) ? dir : dir + QLatin1Char('/');
        if (path.startsWith(prefix) && (below.isEmpty() || path.size() - prefix.size() < below.size())) {
            below = path.mid(prefix.size());
        }
    }
    return below.replace(QLatin1Char('/'), QLatin1Char('-'));
}

QStringList parseKdeTerminalDefaults(const QString &contents)
{
    QStringList values;
    // TerminalApplication carries an exec line (legacy); TerminalService the
    // .desktop id (current Plasma 6). The browser default is intentionally NOT
    // read from kdeglobals — it comes from KApplicationTrader (x-scheme-handler),
    // so a stale BrowserApplication can't shadow the real default. Terminals
    // have no mimetype, so kdeglobals is their only override source.
    forEachIniEntry(contents, QLatin1String("[General]"), [&values](const QString &key, const QString &value) {
        if ((key == QLatin1String("TerminalApplication") || key == QLatin1String("TerminalService")) && !value.isEmpty()) {
            values.append(value);
        }
    });
    return values;
}

QStringList loadKdeTerminalDefaults()
{
    const QString path = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + QStringLiteral("/kdeglobals");
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return {};
    }
    return parseKdeTerminalDefaults(QString::fromUtf8(f.readAll()));
}

QString execBinaryName(const QString &execLine)
{
    // The first argument as the shell splits it: a quoted path with a space
    // is one (port of main 40bc5f3). A line KShell cannot split - an
    // unclosed quote - falls back to its first word.
    KShell::Errors error = KShell::NoError;
    const QStringList args = KShell::splitArgs(execLine.trimmed(), KShell::NoOptions, &error);
    QString token = error == KShell::NoError && !args.isEmpty() ? args.constFirst() : execLine.trimmed().section(QLatin1Char(' '), 0, 0);
    // Drop surrounding quotes from a quoted exec path before taking the basename.
    if (token.startsWith(QLatin1Char('"')) || token.startsWith(QLatin1Char('\''))) {
        token.remove(0, 1);
    }
    if (token.endsWith(QLatin1Char('"')) || token.endsWith(QLatin1Char('\''))) {
        token.chop(1);
    }
    const int slash = token.lastIndexOf(QLatin1Char('/'));
    if (slash >= 0) {
        token = token.mid(slash + 1);
    }
    return token;
}

QStringList readRunnerFavorites(const QExplicitlySharedDataPointer<KSharedConfig> &config)
{
    if (!config) {
        return {};
    }
    // krunnerrc shape: [Plugins][Favorites] plugins=id1,id2,…
    return config->group(QStringLiteral("Plugins")).group(QStringLiteral("Favorites")).readEntry("plugins", QStringList());
}
}
