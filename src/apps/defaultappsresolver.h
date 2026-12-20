/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include <QSet>
#include <QStringList>

#include <functional>

class KConfig;
class KConfigGroup;
#include <QString>

/**
 * Resolves the user's default applications for the search-ranking boost,
 * separated from AppFilterModel so the "which apps are the user's defaults"
 * concern — reading mimeapps.list, KApplicationTrader and kdeglobals — lives on
 * its own. Stateless: AppFilterModel owns the resulting sets (it needs fast
 * per-row lookup and a test seam), this only computes them.
 */
namespace DefaultAppsResolver
{
struct Result {
    /// Role defaults (browser/mail/file-manager via KApplicationTrader, terminal
    /// via kdeglobals) — outrank everything else in the search tiebreak.
    QSet<QString> preferred;
    /// Every app that is a mimeapps.list default for some type — a weaker boost.
    QSet<QString> defaults;
};

/** Read all sources and resolve the current default-app sets. */
[[nodiscard]] Result resolve();

/** The MIME type whose preferred app is the default of @p role - "browser",
 *  "mail", "filemanager", as a preferred://<role> favourite names it (Kickoff
 *  writes those) - or empty for another role ("terminal" has none: see
 *  roleDefault()). */
[[nodiscard]] QString mimeTypeForRole(const QString &role);

/** The storage id of the user's default app for @p role (see
 *  mimeTypeForRole(); "terminal" too), or empty when none is set or the role
 *  is unknown. */
[[nodiscard]] QString roleDefault(const QString &role);

// The parts of resolve(), tested on their own.

/** The default app of each MIME type named in the [Default Applications]
 *  groups of the mimeapps.list files @p paths, most important first. As in
 *  the XDG mime-apps spec: a type's default is the first entry of its list
 *  that is @p installed, in the most important file that names one - an
 *  uninstalled one is passed over, then the next file is asked (review
 *  2026-12-15, A5-SO). Without @p installed every entry counts. Missing
 *  files read as empty; order unspecified. */
[[nodiscard]] QStringList mimeAppsDefaults(const QStringList &paths, const std::function<bool(const QString &)> &installed = {});

/** The mimeapps.list files of the XDG mime-apps spec, most important
 *  first: in each of @p configDirs, then in "applications" under each of
 *  @p dataDirs, the "<desktop>-mimeapps.list" of each of @p desktops
 *  (XDG_CURRENT_DESKTOP, lowercased) before the plain "mimeapps.list". */
[[nodiscard]] QStringList mimeAppsListPaths(const QStringList &configDirs, const QStringList &dataDirs, const QStringList &desktops);

/** The default-app desktop ids of this session: mimeAppsDefaults() over
 *  every mimeapps.list of mimeAppsListPaths(). */
[[nodiscard]] QStringList loadMimeAppsDefaults();

/** Terminal-default values (TerminalApplication / TerminalService) from
 *  kdeglobals' [General] group @p general. Each value is either a
 *  .desktop id or an exec line; resolving it to a storage id is the caller's
 *  job. Empty if none. The browser default is NOT read from kdeglobals — it is
 *  resolved via KApplicationTrader (x-scheme-handler), the authoritative source
 *  System Settings uses; terminals have no mimetype, so kdeglobals is theirs. */
[[nodiscard]] QStringList kdeTerminalDefaults(const KConfigGroup &general);

/** Those terminal-default values from kdeglobals. */
[[nodiscard]] QStringList loadKdeTerminalDefaults();

/** Executable basename from an exec line: "/usr/bin/ghostty --foo" → "ghostty",
 *  "firefox.desktop" → "firefox.desktop" (no path/args). Used to match a KDE
 *  default-terminal exec back to its application. */
[[nodiscard]] QString execBinaryName(const QString &execLine);
}
