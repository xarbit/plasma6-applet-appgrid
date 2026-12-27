/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include <QSharedData> // QExplicitlySharedDataPointer (KSharedConfig::Ptr)
#include <QString>
#include <QStringList>
#include <QVariantList>

#include <functional>

class KSharedConfig;

/**
 * Pure, Plasma-free helpers extracted from AppGridPlugin so the parsing and
 * filesystem-enumeration glue can be unit-tested without constructing the
 * Plasma::Applet.
 */
namespace PluginHelpers
{
/** URL scheme KActivities + KAStats use for desktop-file resources.
 *  Owned here so FrecencyProvider, AppGridPlugin, and any future
 *  consumer share one spelling. */
inline constexpr QLatin1String ApplicationsUrlPrefix{"applications:"};

/** Candidate shells from /etc/shells contents: trimmed, non-empty,
 *  non-comment lines. The caller verifies each path actually exists. */
[[nodiscard]] QStringList parseShells(const QString &contents);

/** Unquoted PRETTY_NAME value from /etc/os-release contents, or empty. */
[[nodiscard]] QString parseOsPrettyName(const QString &contents);

/** The command line that runs @p command in @p shell inside a terminal and
 *  keeps the terminal open afterwards: the command in a child shell of its
 *  own, given as an argument, then the prompt and `read _` - whatever the
 *  command holds (a trailing "&", a "# comment", an unterminated quote, an
 *  exit), the prompt comes. */
[[nodiscard]] QString terminalCommandLine(const QString &shell, const QString &command);

/** Expand a leading ~ to the user's home directory. */
[[nodiscard]] QString expandTilde(const QString &path);

/** One raw directory entry, as a lister reports it. */
struct ListingEntry {
    QString name;
    bool isDir = false;
};

/** Shape raw entries of directory @p dir into the file browser's list,
 *  without touching the file system: drops "." and dot-files, adds ".."
 *  unless @p dir is the root, keeps names containing @p filter
 *  (case-insensitive), sorts dirs first then by name, caps at 200 entries,
 *  and picks each file's icon from its extension. Each entry is a map:
 *  { name, path, isDir, icon }. */
[[nodiscard]] QVariantList shapeListing(const QList<ListingEntry> &entries, const QString &dir, const QString &filter);

/** Split a typed path into the directory to list and a trailing name
 *  filter: "~/Doc" -> {"/home/u", "Doc"} when ~/Doc is not a directory.
 *  Used only as the fallback after listing @p path itself failed. */
struct ListingTarget {
    QString dir;
    QString filter;
};
[[nodiscard]] ListingTarget parentListingTarget(const QString &expandedPath);

/** Synchronous file-browser listing for @p path (tests and tools; the
 *  launcher lists through KIO, off the GUI thread). Supports a partial
 *  trailing name filter, see shapeListing(). */
[[nodiscard]] QVariantList listDirectoryAt(const QString &path);

/** The default app of each MIME type named in the [Default Applications]
 *  sections of mimeapps.list files, given as their contents, most important
 *  first. As in the XDG mime-apps spec: a type's default is the first entry
 *  of its list that is @p installed, in the most important file that names
 *  one - an uninstalled one is passed over, then the next file is asked
 *  (review 2026-12-15, A5-SO). Without @p installed every entry counts.
 *  Order unspecified. */
[[nodiscard]] QStringList mimeAppsDefaults(const QStringList &contentsInPrecedence, const std::function<bool(const QString &)> &installed = {});

/** The default-app desktop ids of this session: mimeAppsDefaults() over
 *  every mimeapps.list the spec names, @p installed telling which entries
 *  are. Does the filesystem reads. */
[[nodiscard]] QStringList loadMimeAppsDefaults(const std::function<bool(const QString &)> &installed);

/** First .desktop local-file path from a KRunner row's "urls" role value
 *  (@p urlsData holds a QList<QUrl>), or empty. Maps a services-runner result
 *  back to its desktop file; the caller takes fileName() for the storage id. */
[[nodiscard]] QString desktopPathFromRunnerUrls(const QVariant &urlsData);

/** The desktop file ID of a .desktop @p path (Desktop Entry spec): its path
 *  below one of the session's applications directories (XDG_DATA_HOME,
 *  XDG_DATA_DIRS), "/" turned to "-" - applications/kde/foo.desktop is
 *  kde-foo.desktop. None for a file outside them: no installed app, a file
 *  (port of main 337aaec and 2dc87249). */
[[nodiscard]] QString desktopFileId(const QString &path);

/** Terminal-default values (TerminalApplication / TerminalService) from the
 *  [General] section of a kdeglobals file's @p contents. Each value is either a
 *  .desktop id or an exec line; resolving it to a storage id is the caller's
 *  job. Empty if none. The browser default is NOT read from kdeglobals — it is
 *  resolved via KApplicationTrader (x-scheme-handler), the authoritative source
 *  System Settings uses; terminals have no mimetype, so kdeglobals is theirs. */
[[nodiscard]] QStringList parseKdeTerminalDefaults(const QString &contents);

/** Those terminal-default values read from the user's kdeglobals. Does the
 *  filesystem read; parsing is parseKdeTerminalDefaults(). */
[[nodiscard]] QStringList loadKdeTerminalDefaults();

/** Executable basename from an exec line: "/usr/bin/ghostty --foo" → "ghostty",
 *  "firefox.desktop" → "firefox.desktop" (no path/args). Used to match a KDE
 *  default-terminal exec back to its application. */
[[nodiscard]] QString execBinaryName(const QString &execLine);

/** Ordered favorite runner plugin IDs from a krunnerrc-shaped @p config: the
 *  [Plugins][Favorites] "plugins" entry. These are the runners KRunner pins
 *  first, in this order; AppGrid feeds them to ResultsModel::setFavoriteIds so
 *  its search results follow the same plugin arrangement the user configured
 *  (#180). Empty when unset or @p config is null. The config is passed in
 *  (rather than opened here) so this stays unit-testable against a temp file. */
[[nodiscard]] QStringList readRunnerFavorites(const QExplicitlySharedDataPointer<KSharedConfig> &config);
}
