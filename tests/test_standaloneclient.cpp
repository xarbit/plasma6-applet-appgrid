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

#include "appgridbuildid.h"
#include "common/dbusnames.h"
#include "system/standaloneclient.h"

#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QRegularExpression>
#include <QScopeGuard>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>
#include <QTimer>

class FakeDaemon : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "dev.xarbit.appgrid.Standalone")

public:
    QStringList calls;
    int versionDelayMs = 500;
    QString buildId = QString::fromLatin1(APPGRID_BUILD_ID);
    // The connection it is registered on (for delayed replies and Quit).
    QString connection = QStringLiteral("fake-daemon");
    // Where an activated daemon reports what it was called with.
    QString callsFile;
    // A hung daemon: takes Quit and keeps its name.
    bool ignoreQuit = false;

public Q_SLOTS:
    QString BuildId(const QDBusMessage &message)
    {
        // Answer late, as a busy or hung daemon does.
        message.setDelayedReply(true);
        const QDBusMessage reply = message.createReply(buildId);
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
    void ToggleCompactFor(const QString &plasmoidId)
    {
        record(QStringLiteral("ToggleCompactFor ") + plasmoidId);
    }
    void Quit()
    {
        record(QStringLiteral("Quit"));
        if (ignoreQuit) {
            return;
        }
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

// A daemon from before BuildId: Version only.
class OldDaemon : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "dev.xarbit.appgrid.Standalone")

public:
    bool quit = false;

public Q_SLOTS:
    QString Version()
    {
        return QStringLiteral("1.9.0");
    }
    void ToggleFor(const QString &)
    {
    }
    void Quit()
    {
        quit = true;
        QDBusConnection bus(QStringLiteral("pre-buildid-daemon"));
        bus.unregisterObject(AppGrid::Dbus::Path);
        bus.unregisterService(AppGrid::Dbus::Service);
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
        // The installed build is this one, unless a test says otherwise.
        setInstalledBuild(QStringLiteral(APPGRID_BUILD_ID));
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

    // A call the daemon refuses (here a method it lacks) is logged, not
    // dropped unseen (review 2026-12-14 second round, D7-DS).
    void aRefusedCallIsLogged()
    {
        auto bus = QDBusConnection::connectToBus(QDBusConnection::SessionBus, QStringLiteral("fake-daemon"));
        QVERIFY(bus.isConnected());
        QVERIFY(bus.registerObject(AppGrid::Dbus::Path, &m_daemon, QDBusConnection::ExportAllSlots));
        QVERIFY(bus.registerService(AppGrid::Dbus::Service));
        QTRY_VERIFY(QDBusConnection::sessionBus().interface()->isServiceRegistered(AppGrid::Dbus::Service));

        QTest::ignoreMessage(QtWarningMsg, QRegularExpression(QStringLiteral("the AppGrid daemon refused NoSuchCall")));
        StandaloneClient client;
        client.triggerAsOwner(QStringLiteral("7"), QStringLiteral("NoSuchCall"));
        QTest::qWait(1500);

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
        stale.buildId = QStringLiteral("0.0.0-stale");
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

    // The Quit goes to the daemon found stale - by its unique name - not to
    // whoever holds the well-known name by then: another client's replace
    // may already have started the fresh one (review 2026-12-14 second
    // round, D3-GLM). Here the name changes hands while the build check is
    // on its way.
    void theQuitReachesTheDaemonFoundStale()
    {
        quitTheDaemon();
        FakeDaemon stale;
        stale.buildId = QStringLiteral("0.0.0-stale");
        stale.versionDelayMs = 400;
        stale.connection = QStringLiteral("stale-a");
        auto busA = QDBusConnection::connectToBus(QDBusConnection::SessionBus, stale.connection);
        FakeDaemon fresh;
        fresh.connection = QStringLiteral("fresh-b");
        auto busB = QDBusConnection::connectToBus(QDBusConnection::SessionBus, fresh.connection);
        const auto cleanup = qScopeGuard([&busA, &busB] {
            busA.unregisterObject(AppGrid::Dbus::Path);
            busA.unregisterService(AppGrid::Dbus::Service);
            busB.unregisterObject(AppGrid::Dbus::Path);
            busB.unregisterService(AppGrid::Dbus::Service);
        });
        QVERIFY(busA.registerObject(AppGrid::Dbus::Path, &stale, QDBusConnection::ExportAllSlots));
        QVERIFY(busA.registerService(AppGrid::Dbus::Service));
        QVERIFY(busB.registerObject(AppGrid::Dbus::Path, &fresh, QDBusConnection::ExportAllSlots));

        StandaloneClient client;
        client.triggerAsOwner(QStringLiteral("7"), AppGrid::Dbus::MethodToggle);
        // The build check is asked of A; before it answers, B takes the name.
        QTest::qWait(150);
        QVERIFY(busA.unregisterService(AppGrid::Dbus::Service));
        QVERIFY(busB.registerService(AppGrid::Dbus::Service));
        QTRY_VERIFY_WITH_TIMEOUT(stale.calls.contains(QStringLiteral("Quit")), 5000);
        QTest::qWait(200);
        QVERIFY2(!fresh.calls.contains(QStringLiteral("Quit")), "the fresh daemon was told to quit");
    }

    // A stale daemon that does not quit: after the timeout ours is launched
    // over it with --replace, carrying what was asked (review 2026-12-14
    // second round, D6-DS: only the path where the old one quits was
    // tested). An "appgrid" on PATH stands in for the binary and records
    // its arguments.
    void aHungStaleDaemonIsReplacedByLaunch()
    {
        QTemporaryDir bin;
        QVERIFY(bin.isValid());
        const QString argsFile = bin.filePath(QStringLiteral("args"));
        {
            QFile script(bin.filePath(QStringLiteral("appgrid")));
            QVERIFY(script.open(QIODevice::WriteOnly));
            script.write(QStringLiteral("#!/bin/sh\necho \"$@\" >> '%1'\n").arg(argsFile).toUtf8());
            script.close();
            QVERIFY(script.setPermissions(script.permissions() | QFileDevice::ExeOwner));
        }
        const QByteArray path = qgetenv("PATH");
        qputenv("PATH", QByteArray(bin.path().toUtf8() + ':' + path));

        quitTheDaemon(); // the one an earlier test activated
        FakeDaemon stale;
        stale.buildId = QStringLiteral("0.0.0-stale");
        stale.versionDelayMs = 0;
        stale.ignoreQuit = true;
        stale.connection = QStringLiteral("hung-daemon");
        auto bus = QDBusConnection::connectToBus(QDBusConnection::SessionBus, stale.connection);
        // It ignores Quit: let go of the name and PATH however this test ends,
        // or the next tests find the name taken.
        const auto cleanup = qScopeGuard([&bus, &path] {
            qputenv("PATH", path);
            bus.unregisterObject(AppGrid::Dbus::Path);
            bus.unregisterService(AppGrid::Dbus::Service);
        });
        QVERIFY(bus.registerObject(AppGrid::Dbus::Path, &stale, QDBusConnection::ExportAllSlots));
        QVERIFY(bus.registerService(AppGrid::Dbus::Service));

        StandaloneClient client;
        client.triggerAsOwner(QStringLiteral("7"), AppGrid::Dbus::MethodToggle);
        QTRY_VERIFY_WITH_TIMEOUT(stale.calls.contains(QStringLiteral("Quit")), 5000);
        QTRY_VERIFY_WITH_TIMEOUT(calledWith(argsFile, "--plasmoid-id=7 --replace"), 8000);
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
        stale.buildId = QStringLiteral("0.0.0-stale");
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

    // The client follows the daemon's name instead of asking the bus on
    // every press (review 2026-12-14 second round, D1-DS: that call blocked
    // plasmashell): one client sees the daemon go, and its next press starts
    // it again.
    void oneClientFollowsTheDaemonGoingAway()
    {
        quitTheDaemon();
        const QString callsFile = writeActivationFile();
        FakeDaemon running;
        running.versionDelayMs = 0;
        running.connection = QStringLiteral("going-daemon");
        auto bus = QDBusConnection::connectToBus(QDBusConnection::SessionBus, running.connection);
        QVERIFY(bus.registerObject(AppGrid::Dbus::Path, &running, QDBusConnection::ExportAllSlots));
        QVERIFY(bus.registerService(AppGrid::Dbus::Service));

        StandaloneClient client;
        client.triggerAsOwner(QStringLiteral("1"), AppGrid::Dbus::MethodToggle);
        QTRY_COMPARE_WITH_TIMEOUT(running.calls, QStringList{QStringLiteral("ToggleFor 1")}, 5000);

        bus.unregisterObject(AppGrid::Dbus::Path);
        bus.unregisterService(AppGrid::Dbus::Service);
        QTRY_VERIFY(!QDBusConnection::sessionBus().interface()->isServiceRegistered(AppGrid::Dbus::Service));
        QTest::qWait(100); // the watcher's signal
        client.triggerAsOwner(QStringLiteral("2"), AppGrid::Dbus::MethodToggle);
        QTRY_VERIFY_WITH_TIMEOUT(calledWith(callsFile, "ToggleFor 2"), 5000);
        quitTheDaemon();
    }

    // QA 2026-12-14, QA4: after an upgrade plasmashell keeps the old core, so
    // this client is as old as a daemon that was not restarted. The daemon
    // is held to the installed build, not to the client: it is replaced.
    void aDaemonAsOldAsThisClientIsReplaced()
    {
        quitTheDaemon();
        setInstalledBuild(QStringLiteral("9.9.9@new"));
        const QString callsFile = writeActivationFile(QStringLiteral("9.9.9@new"));

        FakeDaemon old; // reports this client's own build id
        old.versionDelayMs = 0;
        old.connection = QStringLiteral("old-daemon");
        auto bus = QDBusConnection::connectToBus(QDBusConnection::SessionBus, old.connection);
        QVERIFY(bus.registerObject(AppGrid::Dbus::Path, &old, QDBusConnection::ExportAllSlots));
        QVERIFY(bus.registerService(AppGrid::Dbus::Service));

        StandaloneClient client;
        client.triggerAsOwner(QStringLiteral("4"), AppGrid::Dbus::MethodToggle);
        QTRY_VERIFY_WITH_TIMEOUT(old.calls.contains(QStringLiteral("Quit")), 5000);
        QTRY_VERIFY_WITH_TIMEOUT(calledWith(callsFile, "ToggleFor 4"), 5000);
        QVERIFY(!old.calls.contains(QStringLiteral("ToggleFor 4")));
        quitTheDaemon();
        setInstalledBuild(QStringLiteral(APPGRID_BUILD_ID));
    }

    // An upgrade after the client found the daemon current: plasmashell keeps
    // its client, which checked once and then called on for good, so the old
    // daemon caught the next call itself and launched the new build outside
    // the unit and its slice, until the next login (review 2026-12-15,
    // D1-OP). A new installed build is checked again: the replace goes
    // through activation.
    void anUpgradeAfterTheCheckIsCaught()
    {
        quitTheDaemon();
        setInstalledBuild(QStringLiteral("9.9.9@before"));
        FakeDaemon running;
        running.buildId = QStringLiteral("9.9.9@before");
        running.versionDelayMs = 0;
        running.connection = QStringLiteral("running-daemon");
        auto bus = QDBusConnection::connectToBus(QDBusConnection::SessionBus, running.connection);
        QVERIFY(bus.registerObject(AppGrid::Dbus::Path, &running, QDBusConnection::ExportAllSlots));
        QVERIFY(bus.registerService(AppGrid::Dbus::Service));

        StandaloneClient client;
        client.triggerAsOwner(QStringLiteral("1"), AppGrid::Dbus::MethodToggle);
        QTRY_VERIFY_WITH_TIMEOUT(running.calls.contains(QStringLiteral("ToggleFor 1")), 5000);

        // The package manager installs a new build.
        setInstalledBuild(QStringLiteral("9.9.9@after"));
        const QString callsFile = writeActivationFile(QStringLiteral("9.9.9@after"));
        client.triggerAsOwner(QStringLiteral("2"), AppGrid::Dbus::MethodToggle);
        QTRY_VERIFY_WITH_TIMEOUT(running.calls.contains(QStringLiteral("Quit")), 5000);
        QTRY_VERIFY_WITH_TIMEOUT(calledWith(callsFile, "ToggleFor 2"), 5000);
        QVERIFY(!running.calls.contains(QStringLiteral("ToggleFor 2")));
        quitTheDaemon();
        setInstalledBuild(QStringLiteral(APPGRID_BUILD_ID));
    }

    // `appgrid` run while the daemon runs (the global shortcut starts it)
    // forwards its request. To a stale daemon it went unchecked, which then
    // launched the new build outside the unit (review 2026-12-15, D1-OP).
    // It checks the build as the client does, and replaces a stale daemon
    // through activation.
    void aForwardedRequestReplacesAStaleDaemon()
    {
        quitTheDaemon();
        const QString callsFile = writeActivationFile();
        FakeDaemon stale;
        stale.buildId = QStringLiteral("0.0.0-stale");
        stale.versionDelayMs = 0;
        stale.connection = QStringLiteral("stale-for-forward");
        auto bus = QDBusConnection::connectToBus(QDBusConnection::SessionBus, stale.connection);
        QVERIFY(bus.registerObject(AppGrid::Dbus::Path, &stale, QDBusConnection::ExportAllSlots));
        QVERIFY(bus.registerService(AppGrid::Dbus::Service));

        StandaloneClient::forward(AppGrid::Dbus::MethodToggle, {QStringLiteral("8")});
        QVERIFY(stale.calls.contains(QStringLiteral("Quit")));
        QTRY_VERIFY_WITH_TIMEOUT(calledWith(callsFile, "ToggleFor 8"), 5000);
        QVERIFY(!stale.calls.contains(QStringLiteral("ToggleFor 8")));
        quitTheDaemon();
    }

    // To a current daemon it goes as it is.
    void aForwardedRequestReachesACurrentDaemon()
    {
        quitTheDaemon();
        FakeDaemon current;
        current.versionDelayMs = 0;
        current.connection = QStringLiteral("current-for-forward");
        auto bus = QDBusConnection::connectToBus(QDBusConnection::SessionBus, current.connection);
        QVERIFY(bus.registerObject(AppGrid::Dbus::Path, &current, QDBusConnection::ExportAllSlots));
        QVERIFY(bus.registerService(AppGrid::Dbus::Service));
        StandaloneClient::forward(AppGrid::Dbus::MethodConfigure, {QStringLiteral("9")});
        QCOMPARE(current.calls, QStringList{QStringLiteral("ConfigureFor 9")});
        bus.unregisterObject(AppGrid::Dbus::Path);
        bus.unregisterService(AppGrid::Dbus::Service);
    }

    // The other way round: the daemon is the installed build, this client
    // (plasmashell) the old one. The daemon is kept, every time.
    void anOldClientKeepsTheInstalledDaemon()
    {
        quitTheDaemon();
        setInstalledBuild(QStringLiteral("9.9.9@new"));
        FakeDaemon current;
        current.buildId = QStringLiteral("9.9.9@new");
        current.versionDelayMs = 0;
        current.connection = QStringLiteral("current-daemon");
        auto bus = QDBusConnection::connectToBus(QDBusConnection::SessionBus, current.connection);
        QVERIFY(bus.registerObject(AppGrid::Dbus::Path, &current, QDBusConnection::ExportAllSlots));
        QVERIFY(bus.registerService(AppGrid::Dbus::Service));

        StandaloneClient client;
        client.triggerAsOwner(QStringLiteral("5"), AppGrid::Dbus::MethodToggle);
        client.triggerAsOwner(QStringLiteral("6"), AppGrid::Dbus::MethodToggle);
        QTRY_COMPARE_WITH_TIMEOUT(current.calls, (QStringList{QStringLiteral("ToggleFor 5"), QStringLiteral("ToggleFor 6")}), 5000);
        bus.unregisterObject(AppGrid::Dbus::Path);
        bus.unregisterService(AppGrid::Dbus::Service);
        QTRY_VERIFY(!QDBusConnection::sessionBus().interface()->isServiceRegistered(AppGrid::Dbus::Service));
        setInstalledBuild(QStringLiteral(APPGRID_BUILD_ID));
    }

    // A daemon from before BuildId answers "unknown method": stale.
    void aDaemonWithoutABuildIdIsReplaced()
    {
        quitTheDaemon();
        const QString callsFile = writeActivationFile();
        OldDaemon old;
        auto bus = QDBusConnection::connectToBus(QDBusConnection::SessionBus, QStringLiteral("pre-buildid-daemon"));
        QVERIFY(bus.registerObject(AppGrid::Dbus::Path, &old, QDBusConnection::ExportAllSlots));
        QVERIFY(bus.registerService(AppGrid::Dbus::Service));

        StandaloneClient client;
        client.triggerAsOwner(QStringLiteral("3"), AppGrid::Dbus::MethodToggle);
        QTRY_VERIFY_WITH_TIMEOUT(calledWith(callsFile, "ToggleFor 3"), 5000);
        QVERIFY(old.quit);
        quitTheDaemon();
    }
#endif

private:
    // The build id "installed": the file the build installs, in the test's
    // own data home (ahead of the system's in the lookup).
    static void setInstalledBuild(const QString &buildId)
    {
        const QString dir = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + QStringLiteral("/" APPGRID_APP_ID);
        QDir().mkpath(dir);
        QFile file(dir + QStringLiteral("/build-id"));
        QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
        file.write(buildId.toUtf8() + '\n');
    }

    // Let the daemon a test left on the bus go.
    static void quitTheDaemon()
    {
        auto session = QDBusConnection::sessionBus();
        if (!session.interface()->isServiceRegistered(AppGrid::Dbus::Service).value()) {
            return;
        }
        session.call(QDBusMessage::createMethodCall(AppGrid::Dbus::Service,
                                                    AppGrid::Dbus::Path,
                                                    QStringLiteral("dev.xarbit.appgrid.Standalone"),
                                                    QStringLiteral("Quit")));
        QTRY_VERIFY_WITH_TIMEOUT(!session.interface()->isServiceRegistered(AppGrid::Dbus::Service).value(), 5000);
    }

    // What the bus starts for the name: this binary, as the daemon. Returns
    // the file it reports its calls to (fresh).
    static QString writeActivationFile(const QString &buildId = QString())
    {
        const QString dir = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + QStringLiteral("/dbus-1/services");
        QDir().mkpath(dir);
        const QString callsFile = dir + QStringLiteral("/../activated-calls.txt");
        QFile::remove(callsFile);
        QFile service(dir + QLatin1Char('/') + AppGrid::Dbus::Service + QStringLiteral(".service"));
        if (service.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
            service.write(QStringLiteral("[D-BUS Service]\nName=%1\nExec=%2 --fake-daemon %3 %4\n")
                              .arg(AppGrid::Dbus::Service, QCoreApplication::applicationFilePath(), callsFile, buildId)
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

// Run with --fake-daemon <calls file> [build id] [--ignore-quit]: the daemon
// the bus activates in the stale-daemon tests, reporting its calls to the
// file; --ignore-quit keeps its name on Quit (a hung daemon).
int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    const QStringList args = app.arguments();
    if (args.size() >= 3 && args.at(1) == QLatin1String("--fake-daemon")) {
        FakeDaemon daemon;
        daemon.versionDelayMs = 0;
        daemon.callsFile = args.at(2);
        if (args.size() >= 4 && !args.at(3).startsWith(QLatin1String("--"))) {
            daemon.buildId = args.at(3);
        }
        daemon.ignoreQuit = args.contains(QLatin1String("--ignore-quit"));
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
