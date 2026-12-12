/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "plasmoidbus.h"

#include "appgridconstants.h"

#include <QDBusConnection>
#include <QList>
#include <QPointer>

namespace PlasmoidBus
{
namespace
{
// The live instances in registration order; the first holds the shared path.
QList<QPointer<QObject>> &attached()
{
    static QList<QPointer<QObject>> services;
    return services;
}
}

void attach(QObject *service, const QString &appletId)
{
    auto bus = QDBusConnection::sessionBus();
    bus.registerObject(AppGrid::PlasmoidDbus::pathFor(appletId), service, QDBusConnection::ExportAdaptors);
    // The first instance wins the shared path; later ones fail here, harmlessly.
    bus.registerObject(AppGrid::PlasmoidDbus::Path, service, QDBusConnection::ExportAdaptors);
    bus.registerService(AppGrid::PlasmoidDbus::Service);
    attached().append(service);
}

void detach(QObject *service, const QString &appletId)
{
    auto bus = QDBusConnection::sessionBus();
    bus.unregisterObject(AppGrid::PlasmoidDbus::pathFor(appletId));
    attached().removeAll(service);
    attached().removeAll(nullptr);
    if (bus.objectRegisteredAt(AppGrid::PlasmoidDbus::Path) == service) {
        bus.unregisterObject(AppGrid::PlasmoidDbus::Path);
        if (!attached().isEmpty()) {
            bus.registerObject(AppGrid::PlasmoidDbus::Path, attached().constFirst(), QDBusConnection::ExportAdaptors);
        }
    }
    if (attached().isEmpty()) {
        bus.unregisterService(AppGrid::PlasmoidDbus::Service);
    }
}
}
