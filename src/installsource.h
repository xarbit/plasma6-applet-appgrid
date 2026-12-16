/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include <KService>

#include <QString>
#include <QStringList>

/**
 * Where an installed app came from: "Web App", "Flatpak", "Snap", "AppImage"
 * or "System". Shown on the app and used to pick the Discover backend.
 */
namespace InstallSource
{
// The keys detect() gives, each spelled once (review 2026-12-14, A5-DS).
// QML shows them through js/installsource.js; tests/qml/
// installsource_keys.js holds both sides to one list.
inline constexpr QLatin1String System{"System"};
inline constexpr QLatin1String WebApp{"Web App"};
inline constexpr QLatin1String Flatpak{"Flatpak"};
inline constexpr QLatin1String Snap{"Snap"};
inline constexpr QLatin1String AppImage{"AppImage"};

/** Every key detect() can give: the test's side of the check that
 *  js/installsource.js names the same ones (tests/qml/installsource_keys.js). */
[[nodiscard]] inline QStringList keys()
{
    return {System, WebApp, Flatpak, Snap, AppImage};
}

/** The source of the app with @p exec, installed at @p entryPath. snapd
 *  marks the desktop files it exports with @p snapName (X-SnapInstanceName);
 *  otherwise the export dirs and the exec line tell. Flatpak's X-Flatpak key
 *  is no proof: distro packages ship upstream's .desktop file with it. */
[[nodiscard]] QString detect(const QString &exec, const QString &entryPath, const QString &snapName = {});

/** detect() for @p service. */
[[nodiscard]] QString of(const KService::Ptr &service);
}
