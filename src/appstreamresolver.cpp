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
#include <KService>

#include <QDebug>
#include <QList>
#include <QPointer>

#include <utility>

#ifdef __GLIBC__
#include <malloc.h>
#endif

namespace
{
struct Ask {
    QString desktopId;
    QPointer<QObject> context;
    std::function<void(const QString &)> done;
};

// One load at a time, every ask in the meantime answered from it: a pool is
// a few hundred MB while AppStream rebuilds its cache, and two quick clicks
// on "Manage in Discover" loaded two (review 2026-12-15, A10-SO (b)). GUI
// thread only, as its one caller.
AppStream::Pool *s_pool = nullptr;
QList<Ask> s_asks;
int s_poolsAlive = 0;

QString componentFor(AppStream::Pool *pool, const QString &desktopId)
{
    const auto components = pool->componentsByLaunchable(AppStream::Launchable::KindDesktopId, desktopId);
    for (const AppStream::Component &component : components) {
        if (!component.id().isEmpty()) {
            return component.id();
        }
    }
    return {};
}
}

namespace AppStreamResolver
{
QString declaredComponent(const KService &service)
{
    return service.property<QString>(QStringLiteral("X-AppStream-Component"));
}

int poolsAlive()
{
    return s_poolsAlive;
}

void resolveAsync(const QString &desktopId, QObject *context, std::function<void(const QString &)> done)
{
    s_asks.append({desktopId, context, std::move(done)});
    if (s_pool) {
        return;
    }
    s_pool = new AppStream::Pool;
    ++s_poolsAlive;
    // When the catalogs changed since the user's AppStream cache was written, the
    // load recompiles that cache: a few hundred MB of heap the pool frees when it
    // goes, but that glibc keeps in the daemon's footprint until trimmed.
    QObject::connect(s_pool, &QObject::destroyed, [] {
        --s_poolsAlive;
#ifdef __GLIBC__
        malloc_trim(0);
#endif
    });
    QObject::connect(s_pool, &AppStream::Pool::loadFinished, s_pool, [](bool success) {
        AppStream::Pool *pool = std::exchange(s_pool, nullptr);
        const QList<Ask> asks = std::exchange(s_asks, {});
        if (!success) {
            qCWarning(APPGRID) << "AppStream pool load failed:" << pool->lastError();
        }
        // Answered only while the asker lives; the pool goes either way.
        for (const Ask &ask : asks) {
            if (ask.context) {
                ask.done(success ? componentFor(pool, ask.desktopId) : QString());
            }
        }
        pool->deleteLater();
    });
    s_pool->loadAsync();
}
}
