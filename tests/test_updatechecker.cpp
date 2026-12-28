/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Unit tests for UpdateChecker. Pure-logic only — version comparison,
    input validation, cache round-trip, on-disk hardening. No network,
    no QML, no plasmashell process.
*/

#include "system/updatechecker.h"

#include <QCoreApplication>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QScopeGuard>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QTest>
#include <QUrl>

// A reply that failed, as a dropped network or an HTTP error gives it.
class FailedReply : public QNetworkReply
{
public:
    FailedReply()
    {
        setError(QNetworkReply::HostNotFoundError, QStringLiteral("no network"));
        setAttribute(QNetworkRequest::HttpStatusCodeAttribute, 0);
        open(QIODevice::ReadOnly);
        setFinished(true);
    }
    void abort() override
    {
    }

protected:
    qint64 readData(char *, qint64) override
    {
        return -1;
    }
};

class TestUpdateChecker : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase()
    {
        // Sandbox QStandardPaths so cache lands in a throwaway dir, not
        // ~/.cache/<actual-app>. Tests must not touch the real user state.
        QStandardPaths::setTestModeEnabled(true);
    }

    void cleanup()
    {
        // Each test starts with no cache file.
        QFile::remove(stateFile());
    }

    // --- isNewer ---------------------------------------------------------

    void isNewer_data()
    {
        QTest::addColumn<QString>("candidate");
        QTest::addColumn<QString>("current");
        QTest::addColumn<bool>("expected");

        QTest::newRow("strict newer") << "1.9.0" << "1.8.0" << true;
        QTest::newRow("equal") << "1.8.0" << "1.8.0" << false;
        QTest::newRow("older") << "1.7.9" << "1.8.0" << false;
        QTest::newRow("numeric ordering") << "1.10.0" << "1.9.9" << true;
        QTest::newRow("v prefix on candidate") << "v2.0.0" << "1.9.0" << true;
        QTest::newRow("v prefix on current") << "2.0.0" << "v1.9.0" << true;
        QTest::newRow("v on both") << "v2.0.0" << "v1.9.0" << true;
        QTest::newRow("patch increment") << "1.8.1" << "1.8.0" << true;
        QTest::newRow("minor increment") << "1.9.0" << "1.8.99" << true;
        QTest::newRow("major increment") << "2.0.0" << "1.99.99" << true;
        QTest::newRow("trailing zero ignored") << "1.8.0" << "1.8" << false;
        QTest::newRow("longer is newer") << "1.8.0.1" << "1.8.0" << true;
        QTest::newRow("pre-release older") << "1.8.0-rc1" << "1.8.0" << false;

        // --- Dev-build cases (CMake adds -dev.N+g<sha> when not on a tag) ---
        QTest::newRow("release > dev") << "1.8.0" << "1.8.0-dev.42" << true;
        QTest::newRow("release > dev with build") << "1.8.0" << "1.8.0-dev.42+g1a2b3c4" << true;
        QTest::newRow("dev higher rev count") << "1.8.0-dev.42" << "1.8.0-dev.41" << true;
        QTest::newRow("dev build metadata ignored") << "1.8.0-dev.42+gabcdefg" << "1.8.0-dev.42+gzzzzzzz" << false;
        QTest::newRow("build metadata ignored for release") << "1.8.0+build.99" << "1.8.0" << false;
        QTest::newRow("build metadata ignored both") << "1.8.0+build.99" << "1.8.0+build.1" << false;
        QTest::newRow("rc1 < rc2") << "1.8.0-rc2" << "1.8.0-rc1" << true;
        QTest::newRow("git-describe style") << "1.8.1" << "1.8.0-5-g1a2b3c4" << true;

        // --- Pre-release identifiers compare per SemVer: numeric parts as
        //     numbers, not text ("rc.10" used to rank below "rc.9") ---
        QTest::newRow("rc.10 > rc.9") << "2.0.0-rc.10" << "2.0.0-rc.9" << true;
        QTest::newRow("rc.9 < rc.10") << "2.0.0-rc.9" << "2.0.0-rc.10" << false;
        QTest::newRow("dev.100 > dev.99") << "2.0.0-dev.100+g1a2b3c4" << "2.0.0-dev.99+gabcdefg" << true;
        QTest::newRow("rc10 > rc9 (no dot)") << "2.0.0-rc10" << "2.0.0-rc9" << true;
        QTest::newRow("rc > beta > alpha") << "2.0.0-rc.1" << "2.0.0-beta.5" << true;
        QTest::newRow("numeric < alphanumeric") << "2.0.0-alpha" << "2.0.0-1" << true;
        QTest::newRow("more identifiers is newer") << "2.0.0-rc.1.1" << "2.0.0-rc.1" << true;
        QTest::newRow("equal pre-release") << "2.0.0-rc.3" << "2.0.0-rc.3" << false;
    }

    void isNewer()
    {
        QFETCH(QString, candidate);
        QFETCH(QString, current);
        QFETCH(bool, expected);
        QCOMPARE(UpdateChecker::isNewer(candidate, current), expected);
    }

    // --- isAllowedReleaseUrl -----------------------------------------

    void scheme_data()
    {
        QTest::addColumn<QString>("url");
        QTest::addColumn<bool>("allowed");

        QTest::newRow("release page") << "https://github.com/xarbit/plasma6-applet-appgrid/releases/tag/v1.9.7" << true;
        QTest::newRow("site") << "https://appgrid.xarbit.dev/changelog" << true;
        QTest::newRow("HTTPS uppercase") << "HTTPS://GitHub.com/xarbit/plasma6-applet-appgrid/releases" << true;
        QTest::newRow("other host") << "https://example.com/r" << false;
        // A release's file is a download, not a page to read (review
        // 2026-12-22, Z11).
        QTest::newRow("release asset") << "https://github.com/xarbit/plasma6-applet-appgrid/releases/download/v1.9.7/appgrid.tar.gz" << false;
        QTest::newRow("other repo") << "https://github.com/evil/plasma6-applet-appgrid/releases" << false;
        QTest::newRow("repo name prefix") << "https://github.com/xarbit/plasma6-applet-appgrid-evil/r" << false;
        QTest::newRow("renamed repo") << "https://github.com/xarbit/plasma-appgrid/releases/tag/v2.0.0" << true;
        QTest::newRow("renamed repo asset") << "https://github.com/xarbit/plasma-appgrid/releases/download/v2.0.0/appgrid.tar.gz" << false;
        QTest::newRow("renamed repo prefix") << "https://github.com/xarbit/plasma-appgrid-evil/r" << false;
        QTest::newRow("renamed repo elsewhere") << "https://github.com/evil/plasma-appgrid/releases" << false;
        QTest::newRow("renamed repo up a level") << "https://github.com/xarbit/plasma-appgrid/../evil-repo" << false;
        // Dot segments a browser resolves out of the repository: the prefix
        // held on the raw path.
        QTest::newRow("dot segments") << "https://github.com/xarbit/plasma6-applet-appgrid/../../evil/x" << false;
        QTest::newRow("encoded dot segments") << "https://github.com/xarbit/plasma6-applet-appgrid/%2e%2e/%2E%2E/evil/x" << false;
        QTest::newRow("one level up") << "https://github.com/xarbit/plasma6-applet-appgrid/../evil-repo" << false;
        QTest::newRow("lookalike host") << "https://appgrid.xarbit.dev.evil.com/r" << false;
        QTest::newRow("userinfo") << "https://appgrid.xarbit.dev@evil.com/r" << false;
        QTest::newRow("other port") << "https://appgrid.xarbit.dev:8443/r" << false;
        QTest::newRow("http") << "http://appgrid.xarbit.dev/r" << false;
        QTest::newRow("file scheme") << "file:///etc/passwd" << false;
        QTest::newRow("javascript") << "javascript:alert(1)" << false;
        QTest::newRow("mailto") << "mailto:x@example.com" << false;
        QTest::newRow("data url") << "data:text/html,<h1>x</h1>" << false;
        QTest::newRow("ftp") << "ftp://example.com/r" << false;
        QTest::newRow("ssh") << "ssh://example.com/r" << false;
        QTest::newRow("empty url") << "" << false;
        QTest::newRow("garbage") << "not a url at all" << false;
        QTest::newRow("scheme only") << "https:" << false;
    }

    void scheme()
    {
        QFETCH(QString, url);
        QFETCH(bool, allowed);
        QCOMPARE(UpdateChecker::isAllowedReleaseUrl(QUrl(url)), allowed);
    }

    // --- isValidVersionString -------------------------------------------

    void version_data()
    {
        QTest::addColumn<QString>("version");
        QTest::addColumn<bool>("valid");

        QTest::newRow("plain semver") << "1.8.0" << true;
        QTest::newRow("with v prefix") << "v1.8.0" << true;
        QTest::newRow("two segments") << "1.8" << true;
        QTest::newRow("four segments") << "1.8.0.1" << true;
        QTest::newRow("prerelease") << "1.8.0-rc1" << true;
        QTest::newRow("build metadata") << "1.8.0+build.42" << true;
        QTest::newRow("dotted prerelease") << "1.8.0-rc.1" << true;
        QTest::newRow("dev with sha build") << "1.8.0-dev.42+g1a2b3c4" << true;
        QTest::newRow("git-describe style") << "1.8.0-5-g1a2b3c4" << true;
        QTest::newRow("build metadata only") << "1.8.0+build.42" << true;
        QTest::newRow("rc + build") << "1.8.0-rc1+build.42" << true;

        QTest::newRow("empty") << "" << false;
        QTest::newRow("garbage") << "not.a.version" << false;
        QTest::newRow("trailing junk") << "1.8.0; rm -rf /" << false;
        QTest::newRow("format string bait") << "1.8.0%s%n" << false;
        QTest::newRow("newline injection") << "1.8.0\nMallory" << false;
        QTest::newRow("trailing newline") << "1.8.0\n" << false;
        QTest::newRow("oversize") << QString(200, QLatin1Char('1')) << false;
        QTest::newRow("five segments") << "1.2.3.4.5" << false;
        QTest::newRow("negative") << "-1.0.0" << false;
        QTest::newRow("leading dot") << ".1.0.0" << false;
        QTest::newRow("double v") << "vv1.0.0" << false;
    }

    void version()
    {
        QFETCH(QString, version);
        QFETCH(bool, valid);
        QCOMPARE(UpdateChecker::isValidVersionString(version), valid);
    }

    // --- Cache round-trip + hardening -----------------------------------

    void cacheRoundtrip()
    {
        // A cache file written by hand loads, through the checker's
        // validation, into what it says (no network: saveState is private).
        {
            UpdateChecker uc(QStringLiteral("1.0.0"));
            // No public setters for cache fields — exercise through the
            // file format directly: write our own JSON, load it, verify
            // it round-trips through validation.
            writeCacheFile(QJsonObject{
                {QStringLiteral("latestVersion"), QStringLiteral("1.8.0")},
                {QStringLiteral("releaseUrl"), QStringLiteral("https://github.com/xarbit/plasma6-applet-appgrid/r")},
                {QStringLiteral("etag"), QStringLiteral("abc")},
                {QStringLiteral("lastCheck"), QStringLiteral("2026-01-01T00:00:00Z")},
                {QStringLiteral("etagAge"), 2},
            });
        }
        // Re-construct so loadState runs against the file we just wrote.
        UpdateChecker uc(QStringLiteral("1.0.0"));
        QCOMPARE(uc.latestVersion(), QStringLiteral("1.8.0"));
        QCOMPARE(uc.releaseUrl(), QStringLiteral("https://github.com/xarbit/plasma6-applet-appgrid/r"));
        // 1.8.0 > 1.0.0, hasUpdate should be true coming straight from cache.
        QVERIFY(uc.hasUpdate());
    }

    // A check answered from a cache another process just wrote still answers
    // the press: checkFinished(true), the cached result loaded (D12-DS).
    void checkNowAnswersFromAFreshCache()
    {
        UpdateChecker uc(QStringLiteral("1.0.0"));
        writeCacheFile(QJsonObject{
            {QStringLiteral("latestVersion"), QStringLiteral("1.8.0")},
            {QStringLiteral("releaseUrl"), QStringLiteral("https://github.com/xarbit/plasma6-applet-appgrid/r")},
            {QStringLiteral("lastCheck"), QStringLiteral("2026-01-01T00:00:00Z")},
        });
        QSignalSpy finished(&uc, &UpdateChecker::checkFinished);
        uc.checkNow();
        QCOMPARE(finished.count(), 1);
        QCOMPARE(finished.first().at(0).toBool(), true);
        QVERIFY(uc.hasUpdate());
    }

    // The check goes through the system's proxy (the environment, and the
    // desktop's settings where Qt reads them through libproxy), as KDE's own
    // network use does. The review read it as going direct (review
    // 2026-12-15, Z5-SO = D15-SO); it never did, and this keeps it so.
    void theCheckGoesThroughTheSystemProxy()
    {
        QTcpServer proxy;
        QVERIFY(proxy.listen(QHostAddress::LocalHost));
        const QByteArray url = "http://127.0.0.1:" + QByteArray::number(proxy.serverPort());
        // Whatever proxy the environment had comes back, however this ends.
        const QByteArray lower = qgetenv("https_proxy");
        const QByteArray upper = qgetenv("HTTPS_PROXY");
        const auto restore = qScopeGuard([&lower, &upper] {
            const auto put = [](const char *name, const QByteArray &value) {
                if (value.isEmpty()) {
                    qunsetenv(name);
                } else {
                    qputenv(name, value);
                }
            };
            put("https_proxy", lower);
            put("HTTPS_PROXY", upper);
        });
        qputenv("https_proxy", url);
        qputenv("HTTPS_PROXY", url);
        UpdateChecker uc(QStringLiteral("1.0.0"));
        uc.checkNow();
        const bool reached = proxy.waitForNewConnection(5000);
        QVERIFY2(reached, "the request did not go to the proxy");
        QTcpSocket *socket = proxy.nextPendingConnection();
        QTRY_VERIFY(socket->bytesAvailable() > 0 || socket->waitForReadyRead(100));
        QVERIFY(socket->readAll().startsWith("CONNECT "));
    }

    // A failed check leaves the cache as it was: freshened, the next "Check
    // for updates" answered "up to date" from it within a minute, without
    // asking.
    void aFailedCheckDoesNotFreshenTheCache()
    {
        writeCacheFile(QJsonObject{
            {QStringLiteral("latestVersion"), QStringLiteral("1.0.0")},
            {QStringLiteral("releaseUrl"), QStringLiteral("https://github.com/xarbit/plasma6-applet-appgrid/r")},
            {QStringLiteral("lastCheck"), QStringLiteral("2026-01-01T00:00:00Z")},
        });
        const QDateTime old = QDateTime::currentDateTime().addSecs(-3600);
        {
            QFile f(stateFile());
            QVERIFY(f.open(QIODevice::ReadWrite));
            QVERIFY(f.setFileTime(old, QFileDevice::FileModificationTime));
        }
        UpdateChecker uc(QStringLiteral("1.0.0"));
        QVERIFY(!uc.handleReply(new FailedReply));
        QCOMPARE(QFileInfo(stateFile()).lastModified().toSecsSinceEpoch(), old.toSecsSinceEpoch());
    }

    // Turned on - every daemon start, every Panel widget's first open - with
    // a cache from the last day: no request, the next check a day after
    // that one. Each start made a forced full request, against the "about
    // one a day" the check promises.
    void startingWithADaysCacheAsksNothing()
    {
        writeCacheFile(QJsonObject{
            {QStringLiteral("latestVersion"), QStringLiteral("1.8.0")},
            {QStringLiteral("releaseUrl"), QStringLiteral("https://github.com/xarbit/plasma6-applet-appgrid/r")},
            {QStringLiteral("lastCheck"), QStringLiteral("2026-01-01T00:00:00Z")},
        });
        const QDateTime hourAgo = QDateTime::currentDateTime().addSecs(-3600);
        {
            QFile f(stateFile());
            QVERIFY(f.open(QIODevice::ReadWrite));
            QVERIFY(f.setFileTime(hourAgo, QFileDevice::FileModificationTime));
        }
        UpdateChecker uc(QStringLiteral("1.0.0"));
        uc.setEnabled(true);
        QVERIFY2(!uc.m_network, "no request");
        QVERIFY(uc.hasUpdate());
        QVERIFY(uc.m_periodicTimer.isActive());
        // A day after the cached check (23 h from now), not a day from now.
        QVERIFY2(uc.m_periodicTimer.remainingTime() <= 23 * 60 * 60 * 1000 + 5000, "a day after the cached check, not after now");
    }

    // plasmashell and the appgrid daemon read the same cache: what one wrote,
    // the other loads, whatever the process is called.
    void cacheIsSharedAcrossProcesses()
    {
        const QString name = QCoreApplication::applicationName();
        QCoreApplication::setApplicationName(QStringLiteral("plasmashell"));
        writeCacheFile(QJsonObject{
            {QStringLiteral("latestVersion"), QStringLiteral("1.8.0")},
            {QStringLiteral("releaseUrl"), QStringLiteral("https://github.com/xarbit/plasma6-applet-appgrid/r")},
            {QStringLiteral("lastCheck"), QStringLiteral("2026-01-01T00:00:00Z")},
        });
        QCoreApplication::setApplicationName(QStringLiteral("appgrid"));
        UpdateChecker uc(QStringLiteral("1.0.0"));
        QCoreApplication::setApplicationName(name);
        QCOMPARE(uc.latestVersion(), QStringLiteral("1.8.0"));
    }

    // An older cache's lastCheck - no longer written or read (review
    // 2026-12-14, D6-DS) - does not stop the rest from loading.
    void anOldCachesLastCheckIsIgnored()
    {
        writeCacheFile(QJsonObject{
            {QStringLiteral("latestVersion"), QStringLiteral("1.8.0")},
            {QStringLiteral("releaseUrl"), QStringLiteral("https://github.com/xarbit/plasma6-applet-appgrid/r")},
            {QStringLiteral("etag"), QStringLiteral("abc")},
            {QStringLiteral("lastCheck"), QStringLiteral("2099-01-01T00:00:00Z")},
        });
        UpdateChecker uc(QStringLiteral("1.0.0"));
        QCOMPARE(uc.latestVersion(), QStringLiteral("1.8.0"));
    }

    void cacheRejectsBadScheme()
    {
        writeCacheFile(QJsonObject{
            {QStringLiteral("latestVersion"), QStringLiteral("1.8.0")},
            {QStringLiteral("releaseUrl"), QStringLiteral("javascript:alert(1)")},
            {QStringLiteral("etag"), QString()},
            {QStringLiteral("lastCheck"), QStringLiteral("2026-01-01T00:00:00Z")},
        });
        UpdateChecker uc(QStringLiteral("1.0.0"));
        // Bad URL must NOT survive into m_releaseUrl. The checker should
        // expose an empty string so openReleasePage() has nothing to dispatch.
        QCOMPARE(uc.releaseUrl(), QString());
    }

    void cacheRejectsBadVersion()
    {
        writeCacheFile(QJsonObject{
            {QStringLiteral("latestVersion"), QStringLiteral("1.8.0; rm -rf /")},
            {QStringLiteral("releaseUrl"), QStringLiteral("https://github.com/xarbit/plasma6-applet-appgrid/r")},
            {QStringLiteral("etag"), QString()},
            {QStringLiteral("lastCheck"), QStringLiteral("2026-01-01T00:00:00Z")},
        });
        UpdateChecker uc(QStringLiteral("1.0.0"));
        // Malformed version must not land in state — no update should appear.
        QVERIFY(!uc.hasUpdate());
        QCOMPARE(uc.latestVersion(), QString());
    }

    void cacheRejectsOversizeFile()
    {
        // Pad with whitespace inside a valid-ish JSON envelope until the
        // file is larger than our 16 KiB read cap. loadState should refuse
        // to interpret the truncated tail and bail out cleanly.
        QJsonObject obj{
            {QStringLiteral("latestVersion"), QStringLiteral("1.8.0")},
            {QStringLiteral("releaseUrl"), QStringLiteral("https://github.com/xarbit/plasma6-applet-appgrid/r")},
            {QStringLiteral("padding"), QString(20 * 1024, QLatin1Char('x'))},
            {QStringLiteral("lastCheck"), QStringLiteral("2026-01-01T00:00:00Z")},
        };
        writeCacheFile(obj);
        UpdateChecker uc(QStringLiteral("1.0.0"));
        // The 20 KiB padding pushes the file past the 16 KiB read cap, so
        // loadState's f.read(kMaxResponseBytes) gets a truncated head that
        // can't parse as JSON → nothing is loaded. The cache is rejected
        // outright: no version, no update.
        QVERIFY(!uc.hasUpdate());
        QVERIFY(uc.latestVersion().isEmpty());
    }

    // --- parseManifest (pure JSON → struct) -----------------------------

    void parseManifest_data()
    {
        QTest::addColumn<QByteArray>("json");
        QTest::addColumn<bool>("valid");
        QTest::addColumn<QString>("stableVersion");
        QTest::addColumn<QString>("stableUrl");
        QTest::addColumn<QString>("prereleaseVersion");

        QTest::newRow("stable only") << QByteArray("{\"version\":\"1.8.0\",\"release_notes_url\":\"https://github.com/xarbit/plasma6-applet-appgrid/r\"}")
                                     << true << "1.8.0" << "https://github.com/xarbit/plasma6-applet-appgrid/r" << "";

        QTest::newRow("with prerelease") << QByteArray(
            "{\"version\":\"1.8.0\",\"release_notes_url\":\"https://github.com/xarbit/plasma6-applet-appgrid/r\","
            "\"prerelease\":{\"version\":\"1.9.0-rc.1\","
            "\"release_notes_url\":\"https://github.com/xarbit/plasma6-applet-appgrid/p\"}}")
                                         << true << "1.8.0" << "https://github.com/xarbit/plasma6-applet-appgrid/r" << "1.9.0-rc.1";

        QTest::newRow("missing version") << QByteArray("{\"release_notes_url\":\"https://github.com/xarbit/plasma6-applet-appgrid/r\"}") << false << "" << ""
                                         << "";

        QTest::newRow("malformed version") << QByteArray("{\"version\":\"1.8.0; rm -rf /\"}") << false << "" << "" << "";

        QTest::newRow("bad url scheme") << QByteArray("{\"version\":\"1.8.0\",\"release_notes_url\":\"javascript:alert(1)\"}") << false << "" << "" << "";

        QTest::newRow("prerelease bad version drops only that side") << QByteArray(
            "{\"version\":\"1.8.0\",\"release_notes_url\":\"https://github.com/xarbit/plasma6-applet-appgrid/r\","
            "\"prerelease\":{\"version\":\"not.a.version\","
            "\"release_notes_url\":\"https://github.com/xarbit/plasma6-applet-appgrid/p\"}}")
                                                                     << true << "1.8.0" << "https://github.com/xarbit/plasma6-applet-appgrid/r" << "";

        QTest::newRow("prerelease bad url drops only that side") << QByteArray(
            "{\"version\":\"1.8.0\",\"release_notes_url\":\"https://github.com/xarbit/plasma6-applet-appgrid/r\","
            "\"prerelease\":{\"version\":\"1.9.0-rc.1\","
            "\"release_notes_url\":\"javascript:alert(1)\"}}") << true
                                                                 << "1.8.0" << "https://github.com/xarbit/plasma6-applet-appgrid/r" << "";

        QTest::newRow("garbage json") << QByteArray("not json at all") << false << "" << "" << "";

        QTest::newRow("not an object") << QByteArray("[1, 2, 3]") << false << "" << "" << "";
    }

    void parseManifest()
    {
        QFETCH(QByteArray, json);
        QFETCH(bool, valid);
        QFETCH(QString, stableVersion);
        QFETCH(QString, stableUrl);
        QFETCH(QString, prereleaseVersion);

        const auto result = UpdateChecker::parseManifest(json);
        QCOMPARE(result.valid, valid);
        QCOMPARE(result.stableVersion, stableVersion);
        QCOMPARE(result.stableUrl, stableUrl);
        QCOMPARE(result.prereleaseVersion, prereleaseVersion);
    }

    // --- chooseRelease (channel selection) -------------------------------

    void chooseRelease_data()
    {
        QTest::addColumn<QString>("current");
        QTest::addColumn<QString>("stableV");
        QTest::addColumn<QString>("preV");
        QTest::addColumn<QString>("expectedV");

        QTest::newRow("stable user ignores prerelease") << "1.8.0" << "1.8.0" << "1.9.0-rc.1" << "1.8.0";
        QTest::newRow("prerelease user takes newer prerelease") << "1.8.0-rc.5" << "1.8.0" << "1.9.0-rc.1" << "1.9.0-rc.1";
        QTest::newRow("prerelease user keeps stable when prerelease older") << "1.9.0-rc.1" << "1.9.0" << "1.8.0-rc.1" << "1.9.0";
        QTest::newRow("prerelease user, no prerelease offered") << "1.8.0-rc.1" << "1.8.0" << "" << "1.8.0";
    }

    void chooseRelease()
    {
        QFETCH(QString, current);
        QFETCH(QString, stableV);
        QFETCH(QString, preV);
        QFETCH(QString, expectedV);

        UpdateChecker::ManifestResult m;
        m.valid = true;
        m.stableVersion = stableV;
        m.stableUrl = QStringLiteral("https://example.com/stable");
        m.prereleaseVersion = preV;
        m.prereleaseUrl = preV.isEmpty() ? QString() : QStringLiteral("https://github.com/xarbit/plasma6-applet-appgrid/pre");

        const auto chosen = UpdateChecker::chooseRelease(current, m);
        QCOMPARE(chosen.version, expectedV);
        // The URL travels with the chosen version.
        QCOMPARE(chosen.url,
                 expectedV == preV ? QStringLiteral("https://github.com/xarbit/plasma6-applet-appgrid/pre") : QStringLiteral("https://example.com/stable"));
    }

    // (Removed cacheFilePermissions: saveState() is private and only reachable
    // via the async network reply path, so an offline unit test can't exercise
    // the real permission-tightening — the old test only asserted the perms it
    // set itself. The hardening needs a networked/integration test.)

private:
    static QString stateFile()
    {
        return QStandardPaths::writableLocation(QStandardPaths::GenericCacheLocation) + QStringLiteral("/appgrid/update-checker.json");
    }

    static void writeCacheFile(const QJsonObject &obj)
    {
        const QString path = stateFile();
        QFileInfo(path).absoluteDir().mkpath(QStringLiteral("."));
        QFile f(path);
        QVERIFY2(f.open(QIODevice::WriteOnly | QIODevice::Truncate), "could not open test cache file for writing");
        f.write(QJsonDocument(obj).toJson(QJsonDocument::Compact));
    }
};

QTEST_MAIN(TestUpdateChecker)
#include "test_updatechecker.moc"
