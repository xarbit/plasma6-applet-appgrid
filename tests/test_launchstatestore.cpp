/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Unit tests for LaunchStateStore: the shared per-user launch state (hidden /
    recent apps + launch counts) persisted to appgridrc, the single
    source of truth both plasmoid variants and the daemon read.
*/

#include <QSignalSpy>
#include <QStandardPaths>
#include <QCoreApplication>
#include <QFile>
#include <QDir>
#include <QTemporaryDir>
#include <QTest>

#include <KSharedConfig>

#include "launchstatestore.h"

class TestLaunchStateStore : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    void initTestCase();
    void cleanupTestCase();
    void init();
    void setters_emitAndDedup();
    void hideUnhideAndRecordLaunch();
    void pendingChangesSaveOnDestruction();
    void launchCounts_roundtripThroughFile();
    void persists_acrossInstances();
    void migrateFrom_seedsOnlyAbsentKeys();
    void favoriteFolders_roundtripThroughFile();
    void perActivityFolders_globalAndLocal();
    void pruneDropsUnknownActivityGroups();
    void favoriteLayout_roundtripThroughFile();
    void saveKeepsTheOtherProcesssChange();

private:
    KSharedConfig::Ptr freshConfig();
    int m_seq = 0;
};

void TestLaunchStateStore::initTestCase()
{
    // Keep every read/write inside a throwaway XDG tree.
    QStandardPaths::setTestModeEnabled(true);
}

void TestLaunchStateStore::cleanupTestCase()
{
    // This run's files only (their names carry our process id).
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation);
    const QString prefix = QStringLiteral("appgrid-test-%1-").arg(QCoreApplication::applicationPid());
    for (const QString &name : QDir(dir).entryList({prefix + QStringLiteral("*")}, QDir::Files)) {
        QFile::remove(dir + QLatin1Char('/') + name);
    }
}

void TestLaunchStateStore::init()
{
    ++m_seq;
}

KSharedConfig::Ptr TestLaunchStateStore::freshConfig()
{
    // Wipe every group (not just [General]) so per-activity [Folders] state from
    // an earlier run or test never leaks in.
    // The process id keeps two runs of this test (a parallel ctest, a
    // --repeat, a CI matrix on one runner) off each other's files: test mode
    // shares one config directory per user.
    auto cfg = KSharedConfig::openConfig(QStringLiteral("appgrid-test-%1-%2rc").arg(QCoreApplication::applicationPid()).arg(m_seq));
    const QStringList groups = cfg->groupList();
    for (const QString &group : groups) {
        cfg->deleteGroup(group);
    }
    cfg->sync();
    return cfg;
}

void TestLaunchStateStore::setters_emitAndDedup()
{
    LaunchStateStore store(freshConfig());
    QSignalSpy spy(&store, &LaunchStateStore::hiddenAppsChanged);

    store.setHiddenApps({QStringLiteral("a.desktop")});
    QCOMPARE(spy.count(), 1);
    QCOMPARE(store.hiddenApps(), QStringList{QStringLiteral("a.desktop")});

    // Same value → no signal, no spurious save.
    store.setHiddenApps({QStringLiteral("a.desktop")});
    QCOMPARE(spy.count(), 1);
}

void TestLaunchStateStore::hideUnhideAndRecordLaunch()
{
    auto cfg = freshConfig();
    {
        LaunchStateStore store(cfg);
        QSignalSpy hidden(&store, &LaunchStateStore::hiddenAppsChanged);
        QSignalSpy recent(&store, &LaunchStateStore::recentAppsChanged);
        QSignalSpy counts(&store, &LaunchStateStore::launchCountsChanged);

        store.hide(QStringLiteral("a.desktop"));
        store.hide(QStringLiteral("a.desktop"));
        store.hide(QString());
        QCOMPARE(hidden.count(), 1);
        QVERIFY(store.book().isHidden(QStringLiteral("a.desktop")));
        store.unhide(QStringLiteral("a.desktop"));
        store.unhide(QStringLiteral("a.desktop"));
        QCOMPARE(hidden.count(), 2);
        store.hide(QStringLiteral("b.desktop"));

        store.recordLaunch(QStringLiteral("x.desktop"), 2);
        store.recordLaunch(QStringLiteral("y.desktop"), 2);
        store.recordLaunch(QStringLiteral("x.desktop"), 2);
        store.recordLaunch(QStringLiteral("z.desktop"), 2);
        QCOMPARE(store.recentApps(), QStringList({QStringLiteral("z.desktop"), QStringLiteral("x.desktop")}));
        QCOMPARE(store.book().launchCount(QStringLiteral("x.desktop")), 2);
        QCOMPARE(recent.count(), 4);
        QCOMPARE(counts.count(), 4);
        store.recordLaunch(QString(), 2);
        QCOMPARE(counts.count(), 4);
        QTest::qWait(700); // the debounced save
    }
    LaunchStateStore reread(cfg);
    QCOMPARE(reread.hiddenApps(), QStringList{QStringLiteral("b.desktop")});
    QCOMPARE(reread.book().launchCount(QStringLiteral("x.desktop")), 2);
}

void TestLaunchStateStore::pendingChangesSaveOnDestruction()
{
    auto cfg = freshConfig();
    {
        LaunchStateStore store(cfg);
        store.recordLaunch(QStringLiteral("x.desktop"), 6);
        // Gone before the debounced save fires.
    }
    LaunchStateStore reread(cfg);
    QCOMPARE(reread.recentApps(), QStringList{QStringLiteral("x.desktop")});
}

void TestLaunchStateStore::launchCounts_roundtripThroughFile()
{
    auto cfg = freshConfig();
    {
        LaunchStateStore store(cfg);
        store.setLaunchCounts({{QStringLiteral("a.desktop"), 3}, {QStringLiteral("b.desktop"), 1}});
        QTest::qWait(700); // let the debounced save fire
    }
    // The on-disk form is the "storageId=count" StringList the daemon used.
    const QStringList raw = cfg->group(QStringLiteral("General")).readEntry("launchCounts", QStringList());
    QVERIFY(raw.contains(QStringLiteral("a.desktop=3")));
    QVERIFY(raw.contains(QStringLiteral("b.desktop=1")));

    LaunchStateStore reopened(cfg);
    QCOMPARE(reopened.launchCounts().value(QStringLiteral("a.desktop")).toInt(), 3);
    QCOMPARE(reopened.launchCounts().value(QStringLiteral("b.desktop")).toInt(), 1);
}

void TestLaunchStateStore::persists_acrossInstances()
{
    auto cfg = freshConfig();
    {
        LaunchStateStore store(cfg);
        store.setHiddenApps({QStringLiteral("x.desktop")});
        store.setRecentApps({QStringLiteral("y.desktop")});
        QTest::qWait(700);
    }
    LaunchStateStore reopened(cfg);
    QCOMPARE(reopened.hiddenApps(), QStringList{QStringLiteral("x.desktop")});
    QCOMPARE(reopened.recentApps(), QStringList{QStringLiteral("y.desktop")});
}

void TestLaunchStateStore::migrateFrom_seedsOnlyAbsentKeys()
{
    auto cfg = freshConfig();
    LaunchStateStore store(cfg);
    store.setHiddenApps({QStringLiteral("already.desktop")});
    QTest::qWait(700); // the hidden list is now on disk

    // Migrate a different set: hidden is present, so it must NOT be clobbered;
    // recents/counts are absent, so they seed.
    const bool migrated = store.migrateFrom({QStringLiteral("old.desktop")}, {QStringLiteral("r.desktop")}, {QStringLiteral("c.desktop=5")});
    QVERIFY(migrated);
    QCOMPARE(store.hiddenApps(), QStringList{QStringLiteral("already.desktop")});
    QCOMPARE(store.recentApps(), QStringList{QStringLiteral("r.desktop")});
    QCOMPARE(store.launchCounts().value(QStringLiteral("c.desktop")).toInt(), 5);

    // A second migrate finds every key present → no-op.
    QVERIFY(!store.migrateFrom({QStringLiteral("p.desktop")}, {}, {}));
}

void TestLaunchStateStore::favoriteFolders_roundtripThroughFile()
{
    auto cfg = freshConfig();
    const QVariantList folders = {QVariantMap{
        {QStringLiteral("id"), QStringLiteral("f1")},
        {QStringLiteral("name"), QStringLiteral("Games")},
        {QStringLiteral("members"), QStringList({QStringLiteral("a.desktop"), QStringLiteral("b.desktop")})},
    }};
    {
        LaunchStateStore store(cfg);
        store.setFavoriteArrangement(folders, store.favoriteLayout());
        QTest::qWait(700);
    }
    // On disk: one compact-JSON object per StringList entry. No activity set, so
    // the shared default — the legacy [General] group.
    const QStringList raw = cfg->group(QStringLiteral("General")).readEntry("favoriteFolders", QStringList());
    QCOMPARE(raw.size(), 1);
    QVERIFY(raw.first().contains(QStringLiteral("Games")));

    LaunchStateStore reopened(cfg);
    QCOMPARE(reopened.favoriteFolders().size(), 1);
    QCOMPARE(reopened.favoriteFolders().first().toMap().value(QStringLiteral("id")).toString(), QStringLiteral("f1"));
    QCOMPARE(reopened.favoriteFolders().first().toMap().value(QStringLiteral("members")).toStringList().size(), 2);
}

void TestLaunchStateStore::perActivityFolders_globalAndLocal()
{
    auto cfg = freshConfig();
    const auto folder = [](const QString &id, const QString &name, bool global) {
        QVariantMap m{{QStringLiteral("id"), id}, {QStringLiteral("name"), name}, {QStringLiteral("members"), QStringList{QStringLiteral("a.desktop")}}};
        if (global) {
            m[QStringLiteral("global")] = true;
        }
        return m;
    };
    const auto names = [](const LaunchStateStore &s) {
        QStringList out;
        for (const QVariant &v : s.favoriteFolders()) {
            out << v.toMap().value(QStringLiteral("name")).toString();
        }
        out.sort();
        return out;
    };

    // A global folder, created with scoping off (→ [General]).
    {
        LaunchStateStore store(cfg);
        store.setFavoriteArrangement({folder(QStringLiteral("g"), QStringLiteral("Global"), true)}, store.favoriteLayout());
        QTest::qWait(700);
    }
    // Activity A sees the global folder; add a local one.
    {
        LaunchStateStore store(cfg);
        store.setActivity(QStringLiteral("activity-A"));
        QCOMPARE(names(store), QStringList{QStringLiteral("Global")});
        store.setFavoriteArrangement({folder(QStringLiteral("g"), QStringLiteral("Global"), true), folder(QStringLiteral("a"), QStringLiteral("WorkOnly"), false)}, store.favoriteLayout());
        QTest::qWait(700);
    }
    // A sees both; B and the off/global view see only the global one.
    {
        LaunchStateStore store(cfg);
        store.setActivity(QStringLiteral("activity-A"));
        QCOMPARE(names(store), (QStringList{QStringLiteral("Global"), QStringLiteral("WorkOnly")}));
    }
    {
        LaunchStateStore store(cfg);
        store.setActivity(QStringLiteral("activity-B"));
        QCOMPARE(names(store), QStringList{QStringLiteral("Global")});
    }
    {
        LaunchStateStore store(cfg); // scoping off
        QCOMPARE(names(store), QStringList{QStringLiteral("Global")});
    }
}

void TestLaunchStateStore::pruneDropsUnknownActivityGroups()
{
    auto cfg = freshConfig();
    cfg->group(QStringLiteral("Folders"))
        .group(QStringLiteral("act-A"))
        .writeEntry(QStringLiteral("favoriteLayout"), QStringList{QStringLiteral("app:x.desktop")});
    cfg->group(QStringLiteral("Folders"))
        .group(QStringLiteral("act-B"))
        .writeEntry(QStringLiteral("favoriteLayout"), QStringList{QStringLiteral("app:y.desktop")});
    cfg->sync();

    LaunchStateStore store(cfg);
    store.pruneActivities({QStringLiteral("act-A")}); // B is gone → its group is dropped
    // The store shares cfg, so the in-memory delete is visible without a reparse.
    QVERIFY(cfg->group(QStringLiteral("Folders")).hasGroup(QStringLiteral("act-A")));
    QVERIFY(!cfg->group(QStringLiteral("Folders")).hasGroup(QStringLiteral("act-B")));

    // An empty list means KActivities isn't ready — must not wipe A.
    store.pruneActivities({});
    QVERIFY(cfg->group(QStringLiteral("Folders")).hasGroup(QStringLiteral("act-A")));
}

void TestLaunchStateStore::favoriteLayout_roundtripThroughFile()
{
    auto cfg = freshConfig();
    const QStringList layout = {QStringLiteral("folder:f1"), QStringLiteral("app:c.desktop")};
    {
        LaunchStateStore store(cfg);
        store.setFavoriteArrangement(store.favoriteFolders(), layout);
        QTest::qWait(700);
    }
    LaunchStateStore reopened(cfg);
    QCOMPARE(reopened.favoriteLayout(), layout);
}

// Two launchers (the panel in plasmashell, the daemon) share one file. A
// save writes what this process changed, not its whole picture: one
// process's hide must survive the other's later launch.
void TestLaunchStateStore::saveKeepsTheOtherProcesssChange()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("appgridrc"));
    // Two separate config objects on one file, as two processes have.
    auto panelConfig = KSharedConfig::openConfig(path, KConfig::SimpleConfig);
    auto daemonConfig = KSharedConfig::openConfig(path, KConfig::NoGlobals);
    QVERIFY(panelConfig.data() != daemonConfig.data());
    {
        LaunchStateStore panel(panelConfig);
        LaunchStateStore daemon(daemonConfig);
        panel.setHiddenApps({QStringLiteral("hidden.desktop")});
        daemon.recordLaunch(QStringLiteral("launched.desktop"), 6);
        // Both save when they go: the panel first, then the daemon.
    }
    panelConfig.reset();
    daemonConfig.reset();
    // Read the file itself, as a third process would.
    KConfig file(path, KConfig::SimpleConfig);
    const KConfigGroup general = file.group(QStringLiteral("General"));
    QCOMPARE(general.readEntry("hiddenApps", QStringList()), QStringList{QStringLiteral("hidden.desktop")});
    QCOMPARE(general.readEntry("recentApps", QStringList()), QStringList{QStringLiteral("launched.desktop")});
}

QTEST_MAIN(TestLaunchStateStore)
#include "test_launchstatestore.moc"
