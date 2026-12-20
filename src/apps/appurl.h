/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include "favorites/favoriteid.h"

#include <QFileInfo>
#include <QLatin1String>
#include <QString>

/**
 * The "applications:" URL KActivities and KAStats use for an app resource,
 * and the one rule for adding and removing it. Mirrors favoriteid.js, so the
 * C++ models and the QML helpers agree.
 */
namespace AppUrl
{
inline constexpr QLatin1String Scheme{"applications:"};
/** preferred://<role> - Kickoff's spelling of "the user's browser" (and
 *  mail, file manager, terminal): that role's default app, whichever it is
 *  now (review 2026-12-13, A2-DS). */
inline constexpr QLatin1String PreferredScheme{"preferred://"};

/** The favourite URL for a stored token payload: a bare app storage id gets the
 *  "applications:" scheme; an id that already carries a scheme (a preferred://
 *  favourite) or is a local path (a file favourite, stored bare) is returned
 *  unchanged. */
[[nodiscard]] inline QString toFavoriteId(const QString &payload)
{
    // A document's id (a path, a URL) or one with the scheme already. A
    // colon alone says nothing: a storage id may hold one ("My:App.desktop",
    // review 2026-12-15, C3-SO) - FavoriteId::isDocument is the one rule.
    const bool alreadyComplete = payload.startsWith(Scheme) || payload.startsWith(PreferredScheme) || FavoriteId::isDocument(payload);
    return alreadyComplete ? payload : Scheme + payload;
}

/** @p resource with the "applications:" scheme removed if present, else
 *  unchanged - but an app by the path of its .desktop file (Kickoff's
 *  spelling for one outside the menu, "applications:/…/x.desktop") keeps
 *  it: bare, it would be the document at that path, and was - shown as a
 *  file, and unlinked as one, so it never went (#243). */
[[nodiscard]] inline QString stripScheme(const QString &resource)
{
    if (!resource.startsWith(Scheme)) {
        return resource;
    }
    const QString bare = resource.mid(Scheme.size());
    return FavoriteId::isDocument(bare) ? resource : bare;
}
/** Whether @p path has the shape of a .desktop file by absolute path - all a
 *  launcher hands on as an app's file (KService::entryPath). Guards what
 *  arrives over D-Bus before it reaches a launcher list. The shape only: it
 *  runs on plasmashell's GUI thread, where a stat() of a path on a dead mount
 *  hangs the desktop; the Task Manager resolves the file itself (review
 *  2026-12-14, D8-DS). */
[[nodiscard]] inline bool isDesktopFile(const QString &path)
{
    const QFileInfo info(path);
    return info.isAbsolute() && info.suffix() == QLatin1String("desktop") && !path.contains(QLatin1String("/../"));
}
}
