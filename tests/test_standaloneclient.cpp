/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    StandaloneClient runs in plasmashell: reaching the daemon must never make
    it wait. A fake daemon on a private bus answers Version slowly; trigger()
    returns at once, and the calls arrive afterwards, in order. A daemon of
    another build is asked to quit, and ours is started by D-Bus activation -
    through the unit, in the session's slice - not launched directly: this
    binary, run with --fake-daemon, is what the activation file starts. Runs
    only through run-with-activities.sh (a private bus).
*/

#include "appgridconstants.h"
#include "standaloneclient.h"

#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QTest>
#include <QTimer>

class FakeDaemon : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "dev.xarbit.appgrid.Standalone")

public:
    QStringList calls;
    int versionDelayMs = 500;
    QString version = QString::fromLatin1(APPGRID_VERSION);
    // The connection it is registered on (for delayed replies and Quit).
    QString connection = QStringLiteral("fake-daemon");
    // Where an activated daemon reports what it was called with.
    QString callsFile;

public Q_SLOTS:
    QString Version(const QDBusMessage &message)
    {
        // Answer late, as a busy or hung daemon does.
        message.setDelayedReply(true);
        const QDBusMessage reply = message.createReply(version);
        const QString name = connection;
        QTimer::singleShot(versionDelayMs, this, [reply, name] {
            QDBusConnection(name).send(reply);
        });
        return {};
    }
    void ToggleFor(const QString &plasmoidId)
    {
        record(QStringLiteral("ToggleFor ") + plasmoidId);
    }
    void ConfigureFor(const QString &plasmoidId)
    {
        record(QStringLiteral("ConfigureFor ") + plasmoidId);
    }
    void Quit()
    {
        record(QStringLiteral("Quit"));
        QDBusConnection bus(connection);
        bus.unregisterObject(AppGrid::Dbus::Path);
        bus.unregisterService(AppGrid::Dbus::Service);
    }

private:
    void record(const QString &call)
    {
        calls.append(call);
        if (!callsFile.isEmpty()) {
            QFile file(callsFile);
            if (file.open(QIODevice::Append)) {
                file.write(call.toUtf8() + '\n');
            }
        }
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
    }

    void triggerNeverWaitsOnTheDaemon()
    {
        // The daemon on a connection of its own, so its replies travel the bus
        // like a separate process's would.
        auto bus = QDBusConnection::connectToBus(QDBusConnection::SessionBus, QStringLiteral("fake-daemon"));
        QVERIFY(bus.isConnected());
        QVERIFY(bus.registerObject(AppGrid::Dbus::Path, &m_daemon, QDBusConnection::ExportAllSlots));
        QVERIFY(bus.registerService(AppGrid::Dbus::Service));
        QTRY_VERIFY(QDBusConnection::sessionBus().interface()->isServiceRegistered(AppGrid::Dbus::Service));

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

        bus.unregisterObject(AppGrid::Dbus::Path);
        bus.unregisterService(AppGrid::Dbus::Service);
        QTRY_VERIFY(!QDBusConnection::sessionBus().interface()->isServiceRegistered(AppGrid::Dbus::Service));
    }

#ifdef APPGRID_DBUS_ACTIVATION
    // No daemon running: the call itself starts it, by activation - through
    // the unit, in the session's slice - and is delivered to it.
    void startsTheDaemonThroughActivation()
    {
        const QString callsFile = writeActivationFile();
        StandaloneClient client;
        client.triggerAsOwner(QStringLiteral("5"), AppGrid::Dbus::MethodToggle);
        QTRY_VERIFY_WITH_TIMEOUT(calledWith(callsFile, "ToggleFor 5"), 5000);
        // Let it go, for the next test.
        QDBusMessage quit = QDBusMessage::createMethodCall(AppGrid::Dbus::Service,
                                                           AppGrid::Dbus::Path,
                                                           QStringLiteral("dev.xarbit.appgrid.Standalone"),
                                                           QStringLiteral("Quit"));
        QDBusConnection::sessionBus().call(quit);
        QTRY_VERIFY(!QDBusConnection::sessionBus().interface()->isServiceRegistered(AppGrid::Dbus::Service));
    }

    // No unit to start it (broken, removed by an upgrade): the failure is
    // logged, not dropped (review 2026-12-13, Z7-GLM).
    void aFailedActivationIsLogged()
    {
        if (!qEnvironmentVariableIsSet("APPGRID_TEST_PRIVATE_BUS")) {
            QSKIP("needs a private bus: run through run-with-activities.sh");
        }
        // A unit whose binary is gone - it shadows an installed one, which
        // would otherwise start the real daemon here.
        const QString dir = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + QStringLiteral("/dbus-1/services");
        QDir().mkpath(dir);
        QFile service(dir + QLatin1Char('/') + AppGrid::Dbus::Service + QStringLiteral(".service"));
        QVERIFY(service.open(QIODevice::WriteOnly | QIODevice::Truncate));
        service.write(QStringLiteral("[D-BUS Service]\nName=%1\nExec=/nonexistent/appgrid --daemon\n").arg(AppGrid::Dbus::Service).toUtf8());
        service.close();
        QDBusConnection::sessionBus().interface()->call(QStringLiteral("ReloadConfig"));
        QVERIFY(!QDBusConnection::sessionBus().interface()->isServiceRegistered(AppGrid::Dbus::Service));
        QTest::ignoreMessage(QtWarningMsg, QRegularExpression(QStringLiteral("could not start the AppGrid daemon")));
        StandaloneClient client;
        client.triggerAsOwner(QStringLiteral("3"), AppGrid::Dbus::MethodToggle);
        QTest::qWait(1500);
    }

    // A daemon of another build (an upgrade) is asked to quit; ours is started
    // by activation, as every start is, and gets the call - never launched
    // directly, which would put it outside the unit (and its slice).
    void staleDaemonIsReplacedThroughActivation()
    {
        const QString callsFile = writeActivationFile();

        // The stale daemon, answering at once with another version.
        FakeDaemon stale;
        stale.version = QStringLiteral("0.0.0-stale");
        stale.versionDelayMs = 0;
        stale.connection = QStringLiteral("stale-daemon");
        auto bus = QDBusConnection::connectToBus(QDBusConnection::SessionBus, stale.connection);
        QVERIFY(bus.registerObject(AppGrid::Dbus::Path, &stale, QDBusConnection::ExportAllSlots));
        QVERIFY(bus.registerService(AppGrid::Dbus::Service));

        StandaloneClient client;
        client.triggerAsOwner(QStringLiteral("7"), AppGrid::Dbus::MethodToggle);
        QTRY_VERIFY_WITH_TIMEOUT(stale.calls.contains(QStringLiteral("Quit")), 5000);
        // The activated daemon got the call.
        QTRY_VERIFY_WITH_TIMEOUT(calledWith(callsFile, "ToggleFor 7"), 5000);
        QVERIFY(!stale.calls.contains(QStringLiteral("ToggleFor 7")));
    }

    // After an upgrade plasmashell still holds the old core, so the daemon
    // that replaced the stale one reports a version other than the caller's.
    // It is the installed build: the next trigger reaches it, and it is never
    // asked to quit (it was, on every trigger - review 2026-12-14, D1-GLM).
    void theReplacementIsNotReplacedAgain()
    {
        // The daemon the previous test activated still holds the name: let it go.
        auto session = QDBusConnection::sessionBus();
        session.call(QDBusMessage::createMethodCall(AppGrid::Dbus::Service,
                                                    AppGrid::Dbus::Path,
                                                    QStringLiteral("dev.xarbit.appgrid.Standalone"),
                                                    QStringLiteral("Quit")));
        QTRY_VERIFY_WITH_TIMEOUT(!session.interface()->isServiceRegistered(AppGrid::Dbus::Service).value(), 5000);
        const QString callsFile = writeActivationFile(QStringLiteral("9.9.9-installed"));

        FakeDaemon stale;
        stale.version = QStringLiteral("0.0.0-stale");
        stale.versionDelayMs = 0;
        stale.connection = QStringLiteral("stale-daemon-2");
        auto bus = QDBusConnection::connectToBus(QDBusConnection::SessionBus, stale.connection);
        QVERIFY(bus.registerObject(AppGrid::Dbus::Path, &stale, QDBusConnection::ExportAllSlots));
        QVERIFY(bus.registerService(AppGrid::Dbus::Service));

        StandaloneClient client;
        client.triggerAsOwner(QStringLiteral("7"), AppGrid::Dbus::MethodToggle);
        QTRY_VERIFY_WITH_TIMEOUT(calledWith(callsFile, "ToggleFor 7"), 5000);
        client.triggerAsOwner(QStringLiteral("8"), AppGrid::Dbus::MethodToggle);
        QTRY_VERIFY_WITH_TIMEOUT(calledWith(callsFile, "ToggleFor 8"), 5000);
        QVERIFY2(!calledWith(callsFile, "Quit"), "the replacement was asked to quit");
    }
#endif

private:
    // What the bus starts for the name: this binary, as the daemon. Returns
    // the file it reports its calls to (fresh).
    static QString writeActivationFile(const QString &version = QString())
    {
        const QString dir = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + QStringLiteral("/dbus-1/services");
        QDir().mkpath(dir);
        const QString callsFile = dir + QStringLiteral("/../activated-calls.txt");
        QFile::remove(callsFile);
        QFile service(dir + QLatin1Char('/') + AppGrid::Dbus::Service + QStringLiteral(".service"));
        if (service.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
            service.write(QStringLiteral("[D-BUS Service]\nName=%1\nExec=%2 --fake-daemon %3 %4\n")
                              .arg(AppGrid::Dbus::Service, QCoreApplication::applicationFilePath(), callsFile, version)
                              .toUtf8());
        }
        service.close();
        QDBusConnection::sessionBus().interface()->call(QStringLiteral("ReloadConfig"));
        return callsFile;
    }

    static bool calledWith(const QString &callsFile, const QByteArray &call)
    {
        QFile file(callsFile);
        return file.open(QIODevice::ReadOnly) && file.readAll().contains(call);
    }

    FakeDaemon m_daemon;
};

// Run with --fake-daemon <calls file> [version]: the daemon the bus activates
// in the stale-daemon tests, reporting its calls to the file.
int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    const QStringList args = app.arguments();
    if (args.size() >= 3 && args.at(1) == QLatin1String("--fake-daemon")) {
        FakeDaemon daemon;
        daemon.versionDelayMs = 0;
        daemon.callsFile = args.at(2);
        if (args.size() >= 4) {
            daemon.version = args.at(3);
        }
        daemon.connection = QStringLiteral("activated");
        auto bus = QDBusConnection::connectToBus(QDBusConnection::SessionBus, daemon.connection);
        bus.registerObject(AppGrid::Dbus::Path, &daemon, QDBusConnection::ExportAllSlots);
        bus.registerService(AppGrid::Dbus::Service);
        QTimer::singleShot(10000, &app, &QCoreApplication::quit);
        return app.exec();
    }
    TestStandaloneClient test;
    return QTest::qExec(&test, argc, argv);
}
#include "test_standaloneclient.moc"
