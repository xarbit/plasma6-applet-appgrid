/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include <QFileInfo>
#include <QString>
#include <QStringList>

#include <algorithm>

namespace IconName
{
/** @p icon as a desktop entry's Icon= may give it: an icon name or a local
 *  path (file:// included). Anything else - an http(s) or other URL - comes
 *  back empty, for the view's fallback icon: Kirigami.Icon fetches a URL
 *  it is given, so an entry's Icon=http://… made the launcher contact that
 *  server on every draw (review 2026-12-13, F21-MI). The Desktop Entry spec
 *  allows a name or an absolute path only. */
[[nodiscard]] inline QString safe(const QString &icon)
{
    const qsizetype scheme = icon.indexOf(QLatin1String("://"));
    if (scheme < 0 || icon.startsWith(QLatin1String("file://"))) {
        return icon;
    }
    return {};
}

/** The icon names of the theme's icon files @p paths (KIconLoader's
 *  queryIcons gives files): each once, sorted, the way a chooser lists
 *  them. */
[[nodiscard]] inline QStringList fromPaths(const QStringList &paths)
{
    QStringList names;
    names.reserve(paths.size());
    for (const QString &path : paths) {
        names << QFileInfo(path).completeBaseName();
    }
    names.removeAll(QString());
    std::sort(names.begin(), names.end());
    names.erase(std::unique(names.begin(), names.end()), names.end());
    return names;
}
}
