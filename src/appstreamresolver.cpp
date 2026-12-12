/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "appstreamresolver.h"

#include "appgrid_debug.h"

#include <AppStreamQt/component-box.h>
#include <AppStreamQt/component.h>
#include <AppStreamQt/launchable.h>
#include <AppStreamQt/pool.h>

#include <QDebug>

#ifdef __GLIBC__
#include <malloc.h>
#endif

namespace AppStreamResolver
{
void resolveAsync(const QString &desktopId, QObject *context, std::function<void(const QString &)> done)
{
    auto *pool = new AppStream::Pool;
    // When the catalogs changed since the user's AppStream cache was written, the
    // load recompiles that cache: a few hundred MB of heap the pool frees when it
    // goes, but that glibc keeps in the daemon's footprint until trimmed.
    QObject::connect(pool, &QObject::destroyed, [] {
#ifdef __GLIBC__
        malloc_trim(0);
#endif
    });
    // Free the pool when its load is done, whether or not anyone still waits.
    QObject::connect(pool, &AppStream::Pool::loadFinished, pool, &QObject::deleteLater);
    QObject::connect(pool, &AppStream::Pool::loadFinished, context, [pool, desktopId, done = std::move(done)](bool success) {
        QString id;
        if (success) {
            const auto components = pool->componentsByLaunchable(AppStream::Launchable::KindDesktopId, desktopId);
            for (const AppStream::Component &component : components) {
                if (!component.id().isEmpty()) {
                    id = component.id();
                    break;
                }
            }
        } else {
            qCWarning(APPGRID) << "AppStream pool load failed:" << pool->lastError();
        }
        done(id);
    });
    pool->loadAsync();
}
}
