/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include <QString>
#include <QStringList>
#include <QVariantList>

/**
 * The local system the launcher's prefix modes and terminal commands reach:
 * the installed shells and the file browser's directory listing.
 */
namespace LocalSystem
{
/** Candidate shells from /etc/shells contents: trimmed, non-empty,
 *  non-comment lines. The caller verifies each path actually exists. */
[[nodiscard]] QStringList parseShells(const QString &contents);

/** The shell script that runs @p command in a terminal and keeps it open:
 *  the command, then the prompt given as "$1", then `read _`. Joined with a
 *  newline, not ";", so a command ending in "&" or ";" or carrying a
 *  "# comment" still reaches the prompt. */
[[nodiscard]] QString terminalScript(const QString &command);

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
}
