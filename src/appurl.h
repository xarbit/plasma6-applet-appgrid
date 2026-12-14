/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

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

/** The favourite URL for a stored token payload: a bare app storage id gets the
 *  "applications:" scheme; an id that already carries a scheme (a preferred://
 *  favourite) or is a local path (a file favourite, stored bare) is returned
 *  unchanged. */
[[nodiscard]] inline QString toFavoriteId(const QString &payload)
{
    const bool alreadyComplete = payload.contains(QLatin1Char(':')) || payload.startsWith(QLatin1Char('/'));
    return alreadyComplete ? payload : Scheme + payload;
}

/** @p resource with the "applications:" scheme removed if present, else
 *  unchanged. */
[[nodiscard]] inline QString stripScheme(const QString &resource)
{
    return resource.startsWith(Scheme) ? resource.mid(Scheme.size()) : resource;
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
