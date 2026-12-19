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

}
