/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include <KService>

class KJob;
class QUrl;

/**
 * The one place AppGrid starts an application, opens a document or runs a
 * launch job. Every job gets KIO's default UI delegate, so KIO can ask to
 * trust a non-executable .desktop file and report a failed launch instead of
 * failing silently (#226), and every failure is logged. The jobs delete
 * themselves.
 */
namespace AppLauncher
{
/** Start @p job (a command, terminal or URL job) the same way. */
void start(KJob *job);

/** Start @p service. Returns false (and starts nothing) when it is null. */
bool launch(const KService::Ptr &service);

/** Start a jump-list action of an application. */
void launch(const KServiceAction &action);

/** Open @p url, a document favourite, as Kicker and Kickoff open one: in
 *  its preferred application, and an executable (a script) after KIO has
 *  asked whether to open or to run it (#243). Not for a .desktop file:
 *  KIO would follow a link's URL unasked - openAsText(). */
void open(const QUrl &url);
/** Open @p url as text, whatever its type says: a .desktop file AppGrid
 *  neither runs nor follows. */
void openAsText(const QUrl &url);
/** Run the application the .desktop file @p path describes (#243). KIO
 *  checks that KDE trusts it (KDesktopFile::isAuthorizedDesktopFile) and,
 *  if not, asks the user with its own dialog, which marks it executable on
 *  yes; without a dialog to ask with, it runs nothing. Never bypassed. */
void runDesktopFile(const QString &path);
}
