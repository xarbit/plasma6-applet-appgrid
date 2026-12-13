/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    StandaloneClient runs in plasmashell: reaching the daemon must never make
    it wait. A fake daemon on a private bus answers Version slowly; trigger()
    returns at once, and the calls arrive afterwards, in order. Runs only
    through run-with-activities.sh (a private bus).
*/

#include "appgridconstants.h"
#include "standaloneclient.h"

#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QElapsedTimer>
#include <QTest>
#include <QTimer>

class FakeDaemon : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "dev.xarbit.appgrid.Standalone")

public:
    QStringList calls;
    int versionDelayMs = 500;

public Q_SLOTS:
    QString Version(const QDBusMessage &message)
    {
        // Answer late, as a busy or hung daemon does.
        message.setDelayedReply(true);
        const QDBusMessage reply = message.createReply(QString::fromLatin1(APPGRID_VERSION));
        QTimer::singleShot(versionDelayMs, this, [reply] {
            QDBusConnection(QStringLiteral("fake-daemon")).send(reply);
        });
        return {};
    }
    void ToggleFor(const QString &plasmoidId)
    {
        calls.append(QStringLiteral("ToggleFor ") + plasmoidId);
    }
    void ConfigureFor(const QString &plasmoidId)
    {
        calls.append(QStringLiteral("ConfigureFor ") + plasmoidId);
    }
};

class TestStandaloneClient : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase()
    {
        if (!qEnvironmentVariableIsSet("APPGRID_TEST_PRIVATE_BUS")) {
            QSKIP("claims the daemon's bus name: run through run-with-activities.sh (private bus)");
        }
        // The daemon on a connection of its own, so its replies travel the bus
        // like a separate process's would.
        auto bus = QDBusConnection::connectToBus(QDBusConnection::SessionBus, QStringLiteral("fake-daemon"));
        QVERIFY(bus.isConnected());
        QVERIFY(bus.registerObject(AppGrid::Dbus::Path, &m_daemon, QDBusConnection::ExportAllSlots));
        QVERIFY(bus.registerService(AppGrid::Dbus::Service));
        QTRY_VERIFY(QDBusConnection::sessionBus().interface()->isServiceRegistered(AppGrid::Dbus::Service));
    }

    void triggerNeverWaitsOnTheDaemon()
    {
        StandaloneClient client;
        QElapsedTimer timer;
        timer.start();
        client.triggerAsOwner(QStringLiteral("7"), AppGrid::Dbus::MethodToggle);
        client.triggerAsOwner(QStringLiteral("8"), AppGrid::Dbus::MethodConfigure);
        QVERIFY2(timer.elapsed() < 200, qPrintable(QStringLiteral("trigger blocked %1 ms").arg(timer.elapsed())));

        // Delivered once the version answer came, in the order made.
        QTRY_COMPARE_WITH_TIMEOUT(m_daemon.calls, (QStringList{QStringLiteral("ToggleFor 7"), QStringLiteral("ConfigureFor 8")}), 5000);

        // Known now: the next call goes straight out.
        client.triggerAsOwner(QStringLiteral("9"), AppGrid::Dbus::MethodToggle);
        QTRY_COMPARE(m_daemon.calls.size(), 3);
        QCOMPARE(m_daemon.calls.last(), QStringLiteral("ToggleFor 9"));
    }

private:
    FakeDaemon m_daemon;
};

QTEST_GUILESS_MAIN(TestStandaloneClient)
#include "test_standaloneclient.moc"
