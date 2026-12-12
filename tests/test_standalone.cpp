/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Unit tests for AppGridStandalone's D-Bus surface: every method of the
    interface, called through the adaptor generated from its XML, emits its
    matching Qt signal (the QML entry / main.cpp wire these), and Version()
    reports the build the daemon was compiled as (the plasmoid's stale-daemon
    check compares against it). Registration is not exercised — it needs a live
    session bus — only the method→signal mapping, which is pure.
*/

#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QSignalSpy>
#include <QTest>

#include "appgridstandalone.h"
#include "standaloneadaptor.h"

class TestAppGridStandalone : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    void registerRetriesTakeTheNameOnceFreed();
    void requestsHeldUntilReleased();
    void methodsEmitSignals_data();
    void methodsEmitSignals();
    void versionIsBuildVersion();
};

void TestAppGridStandalone::methodsEmitSignals_data()
{
    QTest::addColumn<QByteArray>("method");
    QTest::addColumn<QByteArray>("signal");

    QTest::newRow("Show") << QByteArray("Show") << QByteArray(SIGNAL(showRequested()));
    QTest::newRow("Hide") << QByteArray("Hide") << QByteArray(SIGNAL(hideRequested()));
    QTest::newRow("Toggle") << QByteArray("Toggle") << QByteArray(SIGNAL(toggleRequested(QString)));
    QTest::newRow("ToggleCompact") << QByteArray("ToggleCompact") << QByteArray(SIGNAL(toggleCompactRequested(QString)));
    QTest::newRow("Configure") << QByteArray("Configure") << QByteArray(SIGNAL(configureRequested(QString)));
    QTest::newRow("Quit") << QByteArray("Quit") << QByteArray(SIGNAL(quitRequested()));
}

void TestAppGridStandalone::methodsEmitSignals()
{
    QFETCH(QByteArray, method);
    QFETCH(QByteArray, signal);

    AppGridStandalone standalone;
    auto *adaptor = new StandaloneAdaptor(&standalone);
    QSignalSpy spy(&standalone, signal.constData());
    QVERIFY(spy.isValid());
    QVERIFY(QMetaObject::invokeMethod(adaptor, method.constData()));
    QCOMPARE(spy.count(), 1);
}

void TestAppGridStandalone::versionIsBuildVersion()
{
    AppGridStandalone standalone;
    auto *adaptor = new StandaloneAdaptor(&standalone);
    QCOMPARE(adaptor->Version(), QStringLiteral(APPGRID_VERSION));
    QVERIFY(!adaptor->Version().isEmpty());
}

// --replace polls registerService() while the old daemon exits: once the
// old owner lets the name go, a retry must take it. Run on a private bus
// (dbus-run-session, see tests/CMakeLists.txt); on the user's own session
// bus the test would compete with a running launcher, so it skips there.
void TestAppGridStandalone::registerRetriesTakeTheNameOnceFreed()
{
    if (!qEnvironmentVariableIsSet("APPGRID_TEST_PRIVATE_BUS")) {
        QSKIP("needs a private session bus (dbus-run-session)");
    }
    auto bus = QDBusConnection::sessionBus();
    QVERIFY(bus.isConnected());
    // The old daemon: another connection holding the name.
    auto old = QDBusConnection::connectToBus(QDBusConnection::SessionBus, QStringLiteral("old-daemon"));
    QVERIFY(old.registerService(AppGridStandalone::serviceName()));

    AppGridStandalone standalone;
    QVERIFY(!standalone.registerService()); // taken: the first try fails
    QVERIFY(!standalone.registerService()); // still taken

    QVERIFY(old.unregisterService(AppGridStandalone::serviceName()));
    QVERIFY(standalone.registerService()); // freed: the next retry takes it
    QCOMPARE(bus.interface()->serviceOwner(AppGridStandalone::serviceName()).value(), bus.baseService());
    QDBusConnection::disconnectFromBus(QStringLiteral("old-daemon"));
}

// The activating call of D-Bus activation reaches the daemon before its QML
// exists; held, it is sent once the QML is there, in order.
void TestAppGridStandalone::requestsHeldUntilReleased()
{
    AppGridStandalone standalone;
    QSignalSpy toggles(&standalone, &AppGridStandalone::toggleRequested);
    QSignalSpy configures(&standalone, &AppGridStandalone::configureRequested);
    standalone.holdRequests();
    standalone.Toggle(QStringLiteral("7"));
    standalone.Configure(QStringLiteral("8"));
    QCOMPARE(toggles.count(), 0);
    QCOMPARE(configures.count(), 0);

    standalone.releaseRequests();
    QCOMPARE(toggles.count(), 1);
    QCOMPARE(toggles.at(0).at(0).toString(), QStringLiteral("7"));
    QCOMPARE(configures.count(), 1);

    standalone.Toggle(QString()); // released: straight through
    QCOMPARE(toggles.count(), 2);
}

QTEST_GUILESS_MAIN(TestAppGridStandalone)
#include "test_standalone.moc"
