/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    The center plasmoids' bus presence: the shared path moves to a surviving
    instance, and the name goes with the last one. Runs on a private bus
    (dbus-run-session, see tests/CMakeLists.txt); on the user's session bus,
    where a running plasmashell owns the name, it skips.
*/

#include "appgridconstants.h"
#include "plasmoidbus.h"

#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QTest>

class TestPlasmoidBus : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void sharedPathAndNameFollowTheLiveInstances()
    {
        if (!qEnvironmentVariableIsSet("APPGRID_TEST_PRIVATE_BUS")) {
            QSKIP("needs a private session bus (dbus-run-session)");
        }
        auto bus = QDBusConnection::sessionBus();
        const auto named = [&bus] {
            return bus.interface()->isServiceRegistered(AppGrid::PlasmoidDbus::Service).value();
        };
        QObject first;
        QObject second;
        PlasmoidBus::attach(&first, QStringLiteral("1"));
        PlasmoidBus::attach(&second, QStringLiteral("2"));
        QVERIFY(named());
        QCOMPARE(bus.objectRegisteredAt(AppGrid::PlasmoidDbus::Path), &first);
        QCOMPARE(bus.objectRegisteredAt(AppGrid::PlasmoidDbus::pathFor(QStringLiteral("2"))), &second);

        // The instance at the shared path goes: the other one takes it over.
        PlasmoidBus::detach(&first, QStringLiteral("1"));
        QCOMPARE(bus.objectRegisteredAt(AppGrid::PlasmoidDbus::Path), &second);
        QVERIFY(!bus.objectRegisteredAt(AppGrid::PlasmoidDbus::pathFor(QStringLiteral("1"))));
        QVERIFY(named());

        // The last one goes: nothing left to answer, so the name goes too.
        PlasmoidBus::detach(&second, QStringLiteral("2"));
        QVERIFY(!bus.objectRegisteredAt(AppGrid::PlasmoidDbus::Path));
        QVERIFY(!named());
    }

    // The two variants are two plugin libraries in one plasmashell: the list
    // of live instances must be the process's, not this library's copy, or
    // the last widget of one variant gives the name up under the other
    // (switching a widget from Panel to Center lost its button settings).
    void theInstancesAreTheProcesss()
    {
        if (!qEnvironmentVariableIsSet("APPGRID_TEST_PRIVATE_BUS")) {
            QSKIP("needs a private session bus (dbus-run-session)");
        }
        QObject widget;
        PlasmoidBus::attach(&widget, QStringLiteral("3"));
        const auto *registry = QCoreApplication::instance()->findChild<QObject *>(QStringLiteral("dev.xarbit.appgrid.plasmoidbus"));
        QVERIFY(registry);
        const QVariantList services = registry->property("services").toList();
        QCOMPARE(services.size(), 1);
        QCOMPARE(services.constFirst().value<QObject *>(), &widget);
        PlasmoidBus::detach(&widget, QStringLiteral("3"));
        QVERIFY(registry->property("services").toList().isEmpty());
    }
};

QTEST_GUILESS_MAIN(TestPlasmoidBus)

#include "test_plasmoidbus.moc"
