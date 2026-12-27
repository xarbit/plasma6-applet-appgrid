/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include <QString>
#include <QStringList>
#include <QUrl>

#include <functional>

/**
 * @brief The id under which AppGrid stores a favourite in KActivities (#64).
 *
 * Pure decision (no KService/KActivities), so it unit-tests headlessly; the
 * model supplies the live menu-id resolver.
 */
namespace FavoriteId
{
/** Looks up an app's menu id by its storage id; empty for none. */
using MenuIdResolver = std::function<QString(const QString &)>;

/**
 * Normalise @p id to its stored form - the one rule for it (review
 * 2026-12-14, R1-DS (C)):
 *  - a document is keyed as KActivities stores it: a local file as its
 *    cleaned path (not a file:// URL), never resolved - resolving stat()ed
 *    the file on the GUI thread (C1-DS) - and any other URL as it is;
 *  - a jump-list action id ("…?action=…") is kept VERBATIM, so the action
 *    survives the round-trip — the whole reason AppGrid owns its favourites
 *    model rather than going through Kicker, which drops it here;
 *  - a plain app id is canonicalised to "applications:<menuId>" via
 *    @p menuIdResolver (called with the bare storage id); one it does not
 *    know is "applications:<id>" as it came, and preferred:// stays as it
 *    is. One app, one stored form, whichever spelling arrives.
 *
 * FavoriteKey (favoritekey.h) is this form as a type.
 */
[[nodiscard]] QString normalized(const QString &id, const MenuIdResolver &menuIdResolver);

/** The document @p id names, as a URL: a stored path as a file URL, any
 *  other id as the URL it is. The one conversion, for storing, linking and
 *  opening a document favourite (review 2026-12-15, C4-SO). */
[[nodiscard]] QUrl documentUrl(const QString &id);

/**
 * True when @p id is a document/file favourite — a local path or a URL whose
 * scheme is neither "applications" nor "preferred". Documents resolve and
 * launch differently from apps (mimetype icon, opened with the default app).
 */
[[nodiscard]] bool isDocument(const QString &id);

/**
 * The entries of @p stored that are the same favourite as @p id: those with
 * the same normalized() form. Older AppGrid versions stored an
 * app both bare ("foo.desktop") and prefixed ("applications:foo.desktop"), so
 * one favourite can have several stored variants; finding, adding and
 * removing a favourite must treat them as one. A jump-list action stays part
 * of the identity (normalized() keeps it verbatim).
 */
[[nodiscard]] QStringList variantsOf(const QStringList &stored, const QString &id, const MenuIdResolver &menuIdResolver);

/**
 * The storage ids the app models key favourites on: each stored id of
 * @p stored without the "applications:" scheme, empty entries dropped, order
 * kept.
 */
[[nodiscard]] QStringList plainIds(const QStringList &stored);
/** The favourite a URL dropped from another program is (#243): a .desktop
 *  file in an applications directory - installed, as KDE and the XDG menu
 *  spec say - is that app ("applications:<menu id>": its path there, '/'
 *  as '-'); one elsewhere is an app by its path, as Kickoff links it
 *  ("applications:/…/x.desktop": shown and run only as KDE trusts it,
 *  AppResolver); any other local file is a document; a URL of a protocol
 *  KIO knows (a web link, a share) is its URL, as Kickoff takes it.
 *  Anything else: empty, nothing. Nothing is read. */
[[nodiscard]] QString ofDroppedUrl(const QUrl &url);
/** Whether @p id is a favourite that is no installed app: a document (a
 *  file, a URL) or an app by the path of its .desktop file - what
 *  AppResolver resolves as a file (#243). By its spelling only. */
[[nodiscard]] bool isNoApp(const QString &id);
/** What a favourite that is no installed app (isNoApp()) points at: a
 *  document or an address whole, "?" and all; an app by the path of its
 *  .desktop file without its jump action ("/opt/x.desktop?action=new" is
 *  "/opt/x.desktop"). */
[[nodiscard]] QString noAppTarget(const QString &id);
}
