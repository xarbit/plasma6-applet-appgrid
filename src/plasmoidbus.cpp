/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "plasmoidbus.h"

#include "appgridconstants.h"

#include <QCoreApplication>
#include <QDBusConnection>
#include <QList>
#include <QVariant>

namespace PlasmoidBus
{
namespace
{
// The live instances in registration order; the first holds the shared path.
// One list per process, kept on the application: the center and the panel
// plugin are two libraries, each with its own copy of this file's static data -
// a list per library let the last instance of one variant give the name up
// while the other variant still had one (switching a widget's variant).
QObject *registry()
{
    const QString name = QStringLiteral("dev.xarbit.appgrid.plasmoidbus");
    QCoreApplication *app = QCoreApplication::instance();
    if (auto *existing = app->findChild<QObject *>(name, Qt::FindDirectChildrenOnly)) {
        return existing;
    }
    auto *created = new QObject(app);
    created->setObjectName(name);
    return created;
}

const char *const servicesProperty = "services";

QList<QObject *> attached()
{
    QList<QObject *> services;
    const QVariantList stored = registry()->property(servicesProperty).toList();
    for (const QVariant &service : stored) {
        services.append(service.value<QObject *>());
    }
    return services;
}

void setAttached(const QList<QObject *> &services)
{
    QVariantList stored;
    for (QObject *service : services) {
        stored.append(QVariant::fromValue(service));
    }
    registry()->setProperty(servicesProperty, stored);
}
}

void attach(QObject *service, const QString &appletId)
{
    auto bus = QDBusConnection::sessionBus();
    bus.registerObject(AppGrid::PlasmoidDbus::pathFor(appletId), service, QDBusConnection::ExportAdaptors);
    // The first instance wins the shared path; later ones fail here, harmlessly.
    bus.registerObject(AppGrid::PlasmoidDbus::Path, service, QDBusConnection::ExportAdaptors);
    bus.registerService(AppGrid::PlasmoidDbus::Service);
    setAttached(attached() << service);
}

void detach(QObject *service, const QString &appletId)
{
    auto bus = QDBusConnection::sessionBus();
    bus.unregisterObject(AppGrid::PlasmoidDbus::pathFor(appletId));
    QList<QObject *> services = attached();
    services.removeAll(service);
    setAttached(services);
    if (bus.objectRegisteredAt(AppGrid::PlasmoidDbus::Path) == service) {
        bus.unregisterObject(AppGrid::PlasmoidDbus::Path);
        if (!services.isEmpty()) {
            bus.registerObject(AppGrid::PlasmoidDbus::Path, services.constFirst(), QDBusConnection::ExportAdaptors);
        }
    }
    if (services.isEmpty()) {
        bus.unregisterService(AppGrid::PlasmoidDbus::Service);
    }
}
}
