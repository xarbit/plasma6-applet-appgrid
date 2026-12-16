/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include <QObject>
#include <QString>

#include <functional>

class KService;

/**
 * Resolves a .desktop id to its canonical AppStream component id via the
 * AppStream::Pool that Kicker and Discover also use — it indexes metainfo from
 * every backend (distro/PackageKit, Flatpak, Snap), so one lookup works
 * regardless of where the app came from.
 *
 * The pool is built per call and freed once the lookup is done, so it never
 * sits resident: a session that never opens "Manage in Discover" maps
 * nothing, and one that does
 * holds the ~30 MB catalogs only for the duration of the lookup. Unlike Kicker,
 * which keeps a process-global pool alive for the whole session — fine inside
 * plasmashell, wasteful for AppGrid's long-lived daemon and a rare action.
 */
namespace AppStreamResolver
{
/** The AppStream component id for a .desktop id (e.g. "org.kde.kate.desktop"),
 *  resolved without blocking the GUI thread: the pool loads on AppStream's own
 *  thread (loadAsync), and @p done then runs on the GUI thread with the id,
 *  or empty when no component matches or the load fails. Not called if
 *  @p context is gone by then. Call from the GUI thread. One pool at a time,
 *  shared by every ask made while it loads, freed after: the catalogs
 *  (~30 MB, more with Flatpak remotes) stay out of a long-lived daemon. */
void resolveAsync(const QString &desktopId, QObject *context, std::function<void(const QString &)> done);

/** The component the app's .desktop entry names in X-AppStream-Component,
 *  read from @p service (KService has the entry's keys: no second parse of
 *  the file, review 2026-12-15, D5-SO). Empty when it names none. */
[[nodiscard]] QString declaredComponent(const KService &service);

/** How many pools are alive now (loading, or about to go): for the tests. */
[[nodiscard]] int poolsAlive();
}
