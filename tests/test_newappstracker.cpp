/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Unit tests for NewAppsTracker: the Kickoff-style new-app detection — a
    persisted installed-apps baseline plus per-app FirstSeen, with a recency
    window - and the rule that a launched app stops being new, with the
    usage fed through a plain UsedApps instead of KActivities.
*/

#include <QDir>
#include "configsync.h"
#include <QFile>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTest>

#include <KConfigGroup>
#include <KSharedConfig>

#include "newappstracker.h"
#include "usedappsprovider.h"

class TestNewAppsTracker : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    void initTestCase();
    void firstRunSeedsBaselineNothingNew();
    void appAbsentFromBaselineIsNew();
    void uninstallPrunesFirstSeen();
    void expiredFirstSeenIsNotNew();
    void freshFirstSeenIsNew();
    void futureFirstSeenIsNotNew();
    void emptyRefreshKeepsBaseline();
    void unchangedRefreshDoesNotReemit();
    void launchedAppIsNoLongerNew();
    void baselineMovesToTheStateFile();

private:
    KSharedConfig::Ptr freshConfig();
    int m_seq = 0;
};

void TestNewAppsTracker::initTestCase()
{
    QStandardPaths::setTestModeEnabled(true);
}

KSharedConfig::Ptr TestNewAppsTracker::freshConfig()
{
    auto cfg = KSharedConfig::openConfig(QStringLiteral("appgrid-newapps-%1rc").arg(++m_seq));
    const QStringList groups = cfg->groupList();
    for (const QString &group : groups) {
        cfg->deleteGroup(group);
    }
    ConfigSync::now(*cfg);
    return cfg;
}

void TestNewAppsTracker::firstRunSeedsBaselineNothingNew()
{
    NewAppsTracker tracker(nullptr, freshConfig());
    tracker.refresh({QStringLiteral("a"), QStringLiteral("b"), QStringLiteral("c")});
    // Empty baseline → everything is treated as already-known; nothing flashes new.
    QVERIFY(tracker.newApps().isEmpty());
}

void TestNewAppsTracker::appAbsentFromBaselineIsNew()
{
    auto cfg = freshConfig();
    NewAppsTracker tracker(nullptr, cfg);
    tracker.refresh({QStringLiteral("a"), QStringLiteral("b")}); // seed baseline
    QSignalSpy spy(&tracker, &NewAppsTracker::newAppsChanged);
    tracker.refresh({QStringLiteral("a"), QStringLiteral("b"), QStringLiteral("d")});
    QCOMPARE(tracker.newApps(), QSet<QString>{QStringLiteral("d")});
    QCOMPARE(spy.count(), 1);
    // Baseline grew on disk so a later run won't re-flag d.
    QVERIFY(cfg->group(QStringLiteral("NewApps")).readEntry("installedApps", QStringList()).contains(QStringLiteral("d")));
}

void TestNewAppsTracker::uninstallPrunesFirstSeen()
{
    auto cfg = freshConfig();
    NewAppsTracker tracker(nullptr, cfg);
    tracker.refresh({QStringLiteral("a")});
    tracker.refresh({QStringLiteral("a"), QStringLiteral("d")}); // d is new
    QCOMPARE(tracker.newApps(), QSet<QString>{QStringLiteral("d")});
    tracker.refresh({QStringLiteral("a")}); // d uninstalled → gone, not new
    QVERIFY(tracker.newApps().isEmpty());
    const QStringList firstSeen = cfg->group(QStringLiteral("NewApps")).readEntry("firstSeen", QStringList());
    QVERIFY(firstSeen.isEmpty());
}

void TestNewAppsTracker::expiredFirstSeenIsNotNew()
{
    auto cfg = freshConfig();
    // An app first seen well outside the 3-day window is no longer new.
    KConfigGroup g = cfg->group(QStringLiteral("NewApps"));
    g.writeEntry("installedApps", QStringList{QStringLiteral("a")});
    g.writeEntry("firstSeen", QStringList{QStringLiteral("a=") + QDate::currentDate().addDays(-5).toString(Qt::ISODate)});
    ConfigSync::now(*cfg);

    NewAppsTracker tracker(nullptr, cfg);
    QVERIFY(tracker.newApps().isEmpty());
}

// A first-seen date in the future (the clock was ahead when it was written:
// a resync, a VM snapshot, a manual change) must not keep the badge until
// that date comes.
void TestNewAppsTracker::futureFirstSeenIsNotNew()
{
    auto cfg = freshConfig();
    KConfigGroup g = cfg->group(QStringLiteral("NewApps"));
    g.writeEntry("installedApps", QStringList{QStringLiteral("a")});
    g.writeEntry("firstSeen", QStringList{QStringLiteral("a=") + QDate::currentDate().addDays(30).toString(Qt::ISODate)});
    ConfigSync::now(*cfg);

    NewAppsTracker tracker(nullptr, cfg);
    QVERIFY(tracker.newApps().isEmpty());
}

void TestNewAppsTracker::freshFirstSeenIsNew()
{
    auto cfg = freshConfig();
    KConfigGroup g = cfg->group(QStringLiteral("NewApps"));
    g.writeEntry("installedApps", QStringList{QStringLiteral("a")});
    g.writeEntry("firstSeen", QStringList{QStringLiteral("a=") + QDate::currentDate().toString(Qt::ISODate)});
    ConfigSync::now(*cfg);

    NewAppsTracker tracker(nullptr, cfg);
    QCOMPARE(tracker.newApps(), QSet<QString>{QStringLiteral("a")});
}

void TestNewAppsTracker::emptyRefreshKeepsBaseline()
{
    auto cfg = freshConfig();
    NewAppsTracker tracker(nullptr, cfg);
    tracker.refresh({QStringLiteral("a"), QStringLiteral("b")}); // seed baseline
    // The model not being loaded yet (empty list) must not wipe the baseline,
    // or a genuinely new app installed while closed would never flag.
    tracker.refresh({});
    QCOMPARE(cfg->group(QStringLiteral("NewApps")).readEntry("installedApps", QStringList()).size(), 2);
}

void TestNewAppsTracker::unchangedRefreshDoesNotReemit()
{
    auto cfg = freshConfig();
    NewAppsTracker tracker(nullptr, cfg);
    tracker.refresh({QStringLiteral("a"), QStringLiteral("b")}); // seed
    tracker.refresh({QStringLiteral("a"), QStringLiteral("b"), QStringLiteral("d")}); // d new
    QCOMPARE(tracker.newApps(), QSet<QString>{QStringLiteral("d")});

    // Re-running with the same install set leaves the badge set untouched → no
    // spurious signal (delegates would needlessly re-evaluate isNewApp).
    QSignalSpy spy(&tracker, &NewAppsTracker::newAppsChanged);
    tracker.refresh({QStringLiteral("a"), QStringLiteral("b"), QStringLiteral("d")});
    QCOMPARE(spy.count(), 0);
    QCOMPARE(tracker.newApps(), QSet<QString>{QStringLiteral("d")});
}

// The half of the rule the badge exists for: launching the app (KActivities
// usage) takes it out of "new" at once.
void TestNewAppsTracker::launchedAppIsNoLongerNew()
{
    auto cfg = freshConfig();
    UsedApps used;
    NewAppsTracker tracker(&used, cfg);
    tracker.refresh({QStringLiteral("a")});
    tracker.refresh({QStringLiteral("a"), QStringLiteral("d")});
    QCOMPARE(tracker.newApps(), QSet<QString>{QStringLiteral("d")});

    QSignalSpy spy(&tracker, &NewAppsTracker::newAppsChanged);
    used.setUsed({QStringLiteral("d")});
    QVERIFY(tracker.newApps().isEmpty());
    QCOMPARE(spy.count(), 1);
}

void TestNewAppsTracker::baselineMovesToTheStateFile()
{
    // A 2.0 pre-release kept the baseline in ~/.config/appgridstaterc.
    const QString name = QStringLiteral("appgridstaterc");
    const QString configDir = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation);
    const QString stateDir = QStandardPaths::writableLocation(QStandardPaths::GenericStateLocation);
    QVERIFY(QDir().mkpath(configDir) && QDir().mkpath(stateDir));
    QFile::remove(stateDir + QLatin1Char('/') + name);
    KSharedConfig::openStateConfig(name)->reparseConfiguration();
    {
        KConfig old(configDir + QLatin1Char('/') + name, KConfig::SimpleConfig);
        old.group(QStringLiteral("NewApps")).writeEntry("installedApps", QStringList{QStringLiteral("a"), QStringLiteral("b")});
        QVERIFY(ConfigSync::now(old));
    }

    NewAppsTracker tracker(nullptr);
    QVERIFY(!QFile::exists(configDir + QLatin1Char('/') + name));
    tracker.refresh({QStringLiteral("a"), QStringLiteral("b"), QStringLiteral("c")});
    // The baseline came along: only c is new.
    QCOMPARE(tracker.newApps(), QSet<QString>{QStringLiteral("c")});
    const KConfig state(stateDir + QLatin1Char('/') + name, KConfig::SimpleConfig);
    QCOMPARE(state.group(QStringLiteral("NewApps")).readEntry("installedApps", QStringList()).size(), 3);
    QFile::remove(stateDir + QLatin1Char('/') + name);
}

QTEST_GUILESS_MAIN(TestNewAppsTracker)
#include "test_newappstracker.moc"
