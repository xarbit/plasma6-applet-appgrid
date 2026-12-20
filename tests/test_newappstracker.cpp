/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Unit tests for NewAppsTracker: the Kickoff-style new-app detection — a
    persisted installed-apps baseline plus per-app FirstSeen, with a recency
    window - and the rule that a launched app stops being new, with the
    usage fed through a plain UsedApps instead of KActivities.
*/

#include "state/configsync.h"
#include <QDir>
#include <QFile>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTest>

#include <unistd.h>

#include <KConfigGroup>
#include <KSharedConfig>

#include "usage/newappstracker.h"
#include "usage/usedapps.h"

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
    void anUnwrittenMoveKeepsTheOldBaseline();
    void legacyFirstSeenListBecomesTheGroup();
    void twoTrackersKeepEachOthersNewApps();
    void forgottenItStartsFresh();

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
    QVERIFY(cfg->group(QStringLiteral("NewApps")).group(QStringLiteral("FirstSeen")).keyList().isEmpty());
}

void TestNewAppsTracker::expiredFirstSeenIsNotNew()
{
    auto cfg = freshConfig();
    // An app first seen well outside the 3-day window is no longer new.
    KConfigGroup g = cfg->group(QStringLiteral("NewApps"));
    g.writeEntry("installedApps", QStringList{QStringLiteral("a")});
    g.group(QStringLiteral("FirstSeen")).writeEntry("a", QDate::currentDate().addDays(-5).toString(Qt::ISODate));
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
    g.group(QStringLiteral("FirstSeen")).writeEntry("a", QDate::currentDate().addDays(30).toString(Qt::ISODate));
    ConfigSync::now(*cfg);

    NewAppsTracker tracker(nullptr, cfg);
    QVERIFY(tracker.newApps().isEmpty());
}

void TestNewAppsTracker::freshFirstSeenIsNew()
{
    auto cfg = freshConfig();
    KConfigGroup g = cfg->group(QStringLiteral("NewApps"));
    g.writeEntry("installedApps", QStringList{QStringLiteral("a")});
    g.group(QStringLiteral("FirstSeen")).writeEntry("a", QDate::currentDate().toString(Qt::ISODate));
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
    auto owned = std::make_unique<UsedApps>();
    UsedApps &used = *owned;
    NewAppsTracker tracker(std::move(owned), cfg);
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

// Review 2026-12-14 (second round), Z4-DS: the old file goes only once the
// state file holds its baseline. Moved into a state file that cannot be
// written, the old one stays for the next start.
void TestNewAppsTracker::anUnwrittenMoveKeepsTheOldBaseline()
{
    if (::geteuid() == 0) {
        QSKIP("root writes into a read-only directory");
    }
    const QString name = QStringLiteral("appgridstaterc");
    const QString configDir = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation);
    const QString stateDir = QStandardPaths::writableLocation(QStandardPaths::GenericStateLocation);
    QVERIFY(QDir().mkpath(configDir) && QDir().mkpath(stateDir));
    QFile::remove(stateDir + QLatin1Char('/') + name);
    KSharedConfig::openStateConfig(name)->reparseConfiguration();
    const QString oldPath = configDir + QLatin1Char('/') + name;
    {
        KConfig old(oldPath, KConfig::SimpleConfig);
        old.group(QStringLiteral("NewApps")).writeEntry("installedApps", QStringList{QStringLiteral("a")});
        QVERIFY(ConfigSync::now(old));
    }
    QVERIFY(QFile::setPermissions(stateDir, QFile::ReadOwner | QFile::ExeOwner));
    {
        NewAppsTracker tracker(nullptr);
    }
    QFile::setPermissions(stateDir, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    QVERIFY2(QFile::exists(oldPath), "the old baseline was deleted, the new one never written");
    QFile::remove(oldPath);
    KSharedConfig::openStateConfig(name)->reparseConfiguration();
}

// The dates of a 2.0 pre-release - one "id=date" list - still count, and the
// next refresh writes them as [NewApps][FirstSeen] (review 2026-12-14, A3-DS).
void TestNewAppsTracker::legacyFirstSeenListBecomesTheGroup()
{
    auto cfg = freshConfig();
    const QString today = QDate::currentDate().toString(Qt::ISODate);
    KConfigGroup g = cfg->group(QStringLiteral("NewApps"));
    g.writeEntry("installedApps", QStringList{QStringLiteral("a"), QStringLiteral("b")});
    g.writeEntry("firstSeen", QStringList{QStringLiteral("a=") + today});
    ConfigSync::now(*cfg);

    NewAppsTracker tracker(nullptr, cfg);
    QCOMPARE(tracker.newApps(), QSet<QString>{QStringLiteral("a")});
    tracker.refresh({QStringLiteral("a"), QStringLiteral("b")});
    QCOMPARE(tracker.newApps(), QSet<QString>{QStringLiteral("a")});
    QVERIFY(!g.hasKey("firstSeen"));
    QCOMPARE(g.group(QStringLiteral("FirstSeen")).readEntry("a", QString()), today);
    QCOMPARE(g.group(QStringLiteral("FirstSeen")).keyList(), QStringList{QStringLiteral("a")});
}

// The daemon and a Panel widget each keep a tracker on the same file: one's
// refresh must not erase the app the other found new (review 2026-12-14,
// A2-DS).
void TestNewAppsTracker::twoTrackersKeepEachOthersNewApps()
{
    auto cfg = freshConfig();
    NewAppsTracker daemon(nullptr, cfg);
    daemon.refresh({QStringLiteral("a")}); // baseline
    // The widget's own handle on the file, as another process has.
    auto other = KSharedConfig::openConfig(cfg->name(), KConfig::SimpleConfig);
    NewAppsTracker widget(nullptr, other);

    daemon.refresh({QStringLiteral("a"), QStringLiteral("d")});
    QCOMPARE(daemon.newApps(), QSet<QString>{QStringLiteral("d")});
    // The widget's file is re-read meanwhile (the launch state re-reads it
    // on every change another process makes): d is in its baseline now.
    other->reparseConfiguration();
    widget.refresh({QStringLiteral("a"), QStringLiteral("d")});
    QCOMPARE(widget.newApps(), QSet<QString>{QStringLiteral("d")});
    cfg->reparseConfiguration();
    QCOMPARE(cfg->group(QStringLiteral("NewApps")).group(QStringLiteral("FirstSeen")).keyList(), QStringList{QStringLiteral("d")});
}

// The badge switched off forgets what it saw (owner, 2026-12-20): on
// again, what is installed then counts as seen - nothing flags, also not
// an app installed while it was off.
void TestNewAppsTracker::forgottenItStartsFresh()
{
    auto cfg = freshConfig();
    NewAppsTracker tracker(nullptr, cfg);
    tracker.refresh({QStringLiteral("a")});
    tracker.refresh({QStringLiteral("a"), QStringLiteral("b")});
    QCOMPARE(tracker.newApps(), QSet<QString>{QStringLiteral("b")});
    tracker.forget();
    QVERIFY(tracker.newApps().isEmpty());
    QVERIFY(!cfg->hasGroup(QStringLiteral("NewApps")));
    NewAppsTracker again(nullptr, cfg);
    again.refresh({QStringLiteral("a"), QStringLiteral("b"), QStringLiteral("c")});
    QVERIFY(again.newApps().isEmpty());
}

QTEST_GUILESS_MAIN(TestNewAppsTracker)
#include "test_newappstracker.moc"
