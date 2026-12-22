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
#include <QFile>
#include <QProcess>
#include <QRegularExpression>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#include "appgridbuildid.h"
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
    void methodNamesAreUnique();
    void forVariantsCarryThePlasmoidId();
    void buildIdIsTheBuild();
    void staleOnlyWhenReplacedByAnotherBuild_data();
    void staleOnlyWhenReplacedByAnotherBuild();
    void aReplacedBinaryIsSeen();
    void aStaleDaemonHandsTheRequestOver();
};

void TestAppGridStandalone::buildIdIsTheBuild()
{
    AppGridStandalone standalone;
    auto *adaptor = new StandaloneAdaptor(&standalone);
    QCOMPARE(adaptor->BuildId(), QStringLiteral(APPGRID_BUILD_ID));
}

// QA 2026-12-14, QA4: a daemon is stale when an upgrade replaced its binary
// and installed another build. Run from a build tree its binary is still
// there: not stale, whatever is installed.
void TestAppGridStandalone::staleOnlyWhenReplacedByAnotherBuild_data()
{
    QTest::addColumn<bool>("replaced");
    QTest::addColumn<QString>("installed");
    QTest::addColumn<bool>("stale");
    QTest::newRow("upgraded") << true << QStringLiteral("new") << true;
    QTest::newRow("reinstalled, same build") << true << QStringLiteral("own") << false;
    QTest::newRow("uninstalled") << true << QString() << false;
    QTest::newRow("a build tree's daemon") << false << QStringLiteral("new") << false;
}

void TestAppGridStandalone::staleOnlyWhenReplacedByAnotherBuild()
{
    QFETCH(bool, replaced);
    QFETCH(QString, installed);
    QFETCH(bool, stale);
    QCOMPARE(AppGridStandalone::isStale(replaced, QStringLiteral("own"), installed), stale);
}

// The kernel's own mark, on a real process: its binary removed under it, as
// a package upgrade does.
void TestAppGridStandalone::aReplacedBinaryIsSeen()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString binary = dir.filePath(QStringLiteral("sleeper"));
    QVERIFY(QFile::copy(QStringLiteral("/usr/bin/sleep"), binary));
    QVERIFY(QFile::setPermissions(binary, QFile::ReadOwner | QFile::ExeOwner));
    QProcess sleeper;
    sleeper.start(binary, {QStringLiteral("30")});
    QVERIFY(sleeper.waitForStarted());
    const QString link = QStringLiteral("/proc/%1/exe").arg(sleeper.processId());
    QVERIFY(!AppGridStandalone::executableReplaced(link));
    QVERIFY(QFile::remove(binary));
    QVERIFY(AppGridStandalone::executableReplaced(link));
    QVERIFY(!AppGridStandalone::executableReplaced()); // this test runs on its own file
    sleeper.kill();
    sleeper.waitForFinished();
}

// Stale: the request starts the installed build with its flags and
// --replace, and this daemon quits instead of acting on it. Current: it acts.
void TestAppGridStandalone::aStaleDaemonHandsTheRequestOver()
{
    AppGridStandalone standalone;
    bool stale = true;
    QList<QStringList> launched;
    standalone.setHandOver(
        [&stale]() {
            return stale;
        },
        [&launched](const QStringList &args) {
            launched.append(args);
        });
    QSignalSpy quit(&standalone, &AppGridStandalone::quitRequested);
    QSignalSpy toggle(&standalone, &AppGridStandalone::toggleRequested);

    standalone.ToggleFor(QStringLiteral("7"));
    QCOMPARE(launched.size(), 1);
    QCOMPARE(launched.last(), (QStringList{QStringLiteral("--plasmoid-id=7"), QStringLiteral("--replace")}));
    QCOMPARE(quit.count(), 1);
    QCOMPARE(toggle.count(), 0);

    standalone.ToggleCompactFor(QString());
    QCOMPARE(launched.last(), (QStringList{QStringLiteral("--compact"), QStringLiteral("--plasmoid-id="), QStringLiteral("--replace")}));
    // The settings are a process of their own: started from here, no
    // newer daemon needed for them.
    QSignalSpy configure(&standalone, &AppGridStandalone::configureRequested);
    standalone.ConfigureFor(QStringLiteral("3"));
    QCOMPARE(launched.size(), 2);
    QTRY_COMPARE(configure.count(), 1);

    // Show too (review 2026-12-14 second round, D1-GLM): it opened the old
    // build's window.
    QSignalSpy show(&standalone, &AppGridStandalone::showRequested);
    standalone.Show();
    QCOMPARE(launched.last(), (QStringList{QStringLiteral("--plasmoid-id="), QStringLiteral("--replace")}));
    QCOMPARE(show.count(), 0);

    stale = false;
    standalone.ToggleFor(QStringLiteral("8"));
    QCOMPARE(launched.size(), 3);
    QCOMPARE(toggle.count(), 1);
    QCOMPARE(quit.count(), 3);
}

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

// The introspection format needs unique method names: gdbus, busctl and
// Python key methods by name, so an overload hid one of the two.
void TestAppGridStandalone::methodNamesAreUnique()
{
    AppGridStandalone standalone;
    auto *adaptor = new StandaloneAdaptor(&standalone);
    const QMetaObject *meta = adaptor->metaObject();
    const int at = meta->indexOfClassInfo("D-Bus Introspection");
    QVERIFY(at >= 0);
    const QString xml = QString::fromUtf8(meta->classInfo(at).value());
    QStringList names;
    static const QRegularExpression method(QStringLiteral("<method name=\"([^\"]+)\""));
    for (auto it = method.globalMatch(xml); it.hasNext();) {
        names.append(it.next().captured(1));
    }
    QVERIFY(names.contains(QStringLiteral("ToggleFor")));
    QStringList unique = names;
    unique.removeDuplicates();
    QCOMPARE(names, unique);
}

void TestAppGridStandalone::forVariantsCarryThePlasmoidId()
{
    AppGridStandalone standalone;
    auto *adaptor = new StandaloneAdaptor(&standalone);
    QSignalSpy toggles(&standalone, &AppGridStandalone::toggleRequested);
    QSignalSpy compacts(&standalone, &AppGridStandalone::toggleCompactRequested);
    QSignalSpy configures(&standalone, &AppGridStandalone::configureRequested);
    QVERIFY(QMetaObject::invokeMethod(adaptor, "ToggleFor", Q_ARG(QString, QStringLiteral("5"))));
    QVERIFY(QMetaObject::invokeMethod(adaptor, "ToggleCompactFor", Q_ARG(QString, QStringLiteral("6"))));
    QVERIFY(QMetaObject::invokeMethod(adaptor, "ConfigureFor", Q_ARG(QString, QStringLiteral("7"))));
    QCOMPARE(toggles.at(0).at(0).toString(), QStringLiteral("5"));
    QCOMPARE(compacts.at(0).at(0).toString(), QStringLiteral("6"));
    QCOMPARE(configures.at(0).at(0).toString(), QStringLiteral("7"));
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
    standalone.ToggleFor(QStringLiteral("7"));
    standalone.ConfigureFor(QStringLiteral("8"));
    QCOMPARE(toggles.count(), 0);
    QCOMPARE(configures.count(), 0);

    standalone.releaseRequests();
    QCOMPARE(toggles.count(), 1);
    QCOMPARE(toggles.at(0).at(0).toString(), QStringLiteral("7"));
    QCOMPARE(configures.count(), 1);

    standalone.Toggle(); // released: straight through
    QCOMPARE(toggles.count(), 2);
}

QTEST_GUILESS_MAIN(TestAppGridStandalone)
#include "test_standalone.moc"
