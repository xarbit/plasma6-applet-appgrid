/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Unit tests for LaunchStateStore: the shared per-user launch state both
    plasmoid variants and the daemon read - the hidden apps and the
    favourites folders in appgridrc, the recents and launch counts in the
    state file - and the moves of the older layouts into it.
*/

#include "configsync.h"
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QSignalSpy>
#include <QStandardPaths>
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
    void recentsKeepTheHistoryLength();
    void pendingChangesSaveOnDestruction();
    void launchCounts_roundtripThroughFile();
    void persists_acrossInstances();
    void favoriteFolders_roundtripThroughFile();
    void perActivityFolders_globalAndLocal();
    void anActivityStartsWithTheGlobalOrder();
    void pruneDropsUnknownActivityGroups();
    void anUnknownScopeWritesNoFolders();
    void switchingActivitySavesTheOutgoingEdit();
    void aHideInOneLauncherReachesTheOther();
    void aLaunchInOneLauncherReachesTheOther();
    void aPruneInOneLauncherReachesTheOther();
    void saveKeepsTheOtherProcesssChange();
    void launchesInTwoProcessesBothCount();
    void aFolderSaveKeepsTheOtherLaunchersFolder();
    void anEditIsSavedAtOnceAndRefreshReadsIt();
    void anEditHeldWhileTheScopeIsUnknownSurvivesARefresh();
    void stateGoesToTheStateFile();
    void migrateMovesStateOutOfTheConfig();
    void migrateConvertsJsonFolders();
    void theSwipeBackHintIsLearnedForGood();
    void theSwipeBackHintIsLearnedInEveryLauncher();

private:
    KSharedConfig::Ptr freshConfig();
    // A state file of this run's own, empty, opened as the store opens
    // appgridstaterc: by its absolute path (openStateConfig).
    KSharedConfig::Ptr freshStateConfig();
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
    const QString prefix = QStringLiteral("appgrid-test-%1-").arg(QCoreApplication::applicationPid());
    for (const QStandardPaths::StandardLocation location : {QStandardPaths::GenericConfigLocation, QStandardPaths::GenericStateLocation}) {
        const QDir dir(QStandardPaths::writableLocation(location));
        for (const QString &name : dir.entryList({prefix + QStringLiteral("*")}, QDir::Files)) {
            QFile::remove(dir.filePath(name));
        }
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
    ConfigSync::now(*cfg);
    return cfg;
}

KSharedConfig::Ptr TestLaunchStateStore::freshStateConfig()
{
    const QString stateDir = QStandardPaths::writableLocation(QStandardPaths::GenericStateLocation);
    if (!QDir().mkpath(stateDir)) {
        return {};
    }
    const QString name = QStringLiteral("appgrid-test-%1-state-%2rc").arg(QCoreApplication::applicationPid()).arg(m_seq);
    QFile::remove(QDir(stateDir).filePath(name));
    return KSharedConfig::openStateConfig(name);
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

        store.recordLaunch(QStringLiteral("x.desktop"));
        store.recordLaunch(QStringLiteral("y.desktop"));
        store.recordLaunch(QStringLiteral("x.desktop"));
        store.recordLaunch(QStringLiteral("z.desktop"));
        QCOMPARE(store.recentApps(), (QStringList{QStringLiteral("z.desktop"), QStringLiteral("x.desktop"), QStringLiteral("y.desktop")}));
        QCOMPARE(store.book().launchCount(QStringLiteral("x.desktop")), 2);
        QCOMPARE(recent.count(), 4);
        QCOMPARE(counts.count(), 4);
        store.recordLaunch(QString());
        QCOMPARE(counts.count(), 4);
        QTest::qWait(700); // the debounced save
    }
    LaunchStateStore reread(cfg);
    QCOMPARE(reread.hiddenApps(), QStringList{QStringLiteral("b.desktop")});
    QCOMPARE(reread.book().launchCount(QStringLiteral("x.desktop")), 2);
}

// The history does not depend on what a view shows: it keeps the last
// RecentHistoryLength launches, newest first (#216).
void TestLaunchStateStore::recentsKeepTheHistoryLength()
{
    LaunchStateStore store(KSharedConfig::openConfig(QString(), KConfig::SimpleConfig));
    for (int i = 1; i <= LaunchStateStore::RecentHistoryLength + 5; ++i) {
        store.recordLaunch(QStringLiteral("app-%1.desktop").arg(i));
    }
    QCOMPARE(store.recentApps().size(), LaunchStateStore::RecentHistoryLength);
    QCOMPARE(store.recentApps().first(), QStringLiteral("app-%1.desktop").arg(LaunchStateStore::RecentHistoryLength + 5));
    QCOMPARE(store.recentApps().last(), QStringLiteral("app-6.desktop"));
}

void TestLaunchStateStore::pendingChangesSaveOnDestruction()
{
    auto cfg = freshConfig();
    {
        LaunchStateStore store(cfg);
        store.recordLaunch(QStringLiteral("x.desktop"));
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
        // An app action's key carries a '=' of its own.
        store.setLaunchCounts({{QStringLiteral("a.desktop"), 3}, {QStringLiteral("b.desktop?action=new-window"), 1}});
        QTest::qWait(700); // let the debounced save fire
    }
    // On disk: an entry per app in [LaunchCounts].
    const KConfigGroup counts = cfg->group(QStringLiteral("LaunchCounts"));
    QCOMPARE(counts.readEntry("a.desktop", 0), 3);
    QCOMPARE(counts.readEntry("b.desktop?action=new-window", 0), 1);
    QVERIFY(!cfg->group(QStringLiteral("General")).hasKey("launchCounts"));

    // Read back from the file itself, not the shared in-memory copy.
    cfg->reparseConfiguration();
    LaunchStateStore reopened(cfg);
    QCOMPARE(reopened.launchCounts().value(QStringLiteral("a.desktop")).toInt(), 3);
    QCOMPARE(reopened.launchCounts().value(QStringLiteral("b.desktop?action=new-window")).toInt(), 1);
    QCOMPARE(reopened.launchCounts().size(), 2);

    // A count gone from the store is gone from the file.
    reopened.setLaunchCounts({{QStringLiteral("a.desktop"), 3}});
    QTest::qWait(700);
    QVERIFY(!cfg->group(QStringLiteral("LaunchCounts")).hasKey("b.desktop?action=new-window"));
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

void TestLaunchStateStore::favoriteFolders_roundtripThroughFile()
{
    auto cfg = freshConfig();
    const FavoritesFolderLogic::Layout arrangement{
        {{QStringLiteral("f2"), QStringLiteral("Games, old"), {QStringLiteral("a.desktop"), QStringLiteral("b.desktop")}},
         {QStringLiteral("f1"), QStringLiteral("Empty"), {}}},
        {QStringLiteral("folder:f2"), QStringLiteral("app:c.desktop"), QStringLiteral("folder:f1")}};
    {
        LaunchStateStore store(cfg);
        store.setFavoriteArrangement(arrangement);
        QTest::qWait(700);
    }
    // On disk: a group per folder; no activity set, so at the top level.
    const KConfigGroup f2 = cfg->group(QStringLiteral("FavoriteFolders")).group(QStringLiteral("f2"));
    QCOMPARE(f2.readEntry("Name", QString()), QStringLiteral("Games, old"));
    QCOMPARE(f2.readEntry("Members", QStringList()), (QStringList{QStringLiteral("a.desktop"), QStringLiteral("b.desktop")}));
    QCOMPARE(cfg->group(QStringLiteral("General")).readEntry("favoriteLayout", QStringList()), arrangement.tokens);

    LaunchStateStore reopened(cfg);
    QCOMPARE(reopened.favoriteArrangement().tokens, arrangement.tokens);
    QCOMPARE(reopened.favoriteArrangement().folders.size(), 2);
    QCOMPARE(reopened.favoriteArrangement().folders.at(1), arrangement.folders.at(0));

    // A folder gone from the arrangement is gone from the file.
    reopened.setFavoriteArrangement({{arrangement.folders.at(0)}, {QStringLiteral("folder:f2")}});
    QTest::qWait(700);
    QVERIFY(!cfg->group(QStringLiteral("FavoriteFolders")).hasGroup(QStringLiteral("f1")));
}

void TestLaunchStateStore::perActivityFolders_globalAndLocal()
{
    auto cfg = freshConfig();
    const auto folder = [](const QString &id, const QString &name, bool global) {
        return FavoritesFolderLogic::Folder{id, name, {QStringLiteral("a.desktop")}, global};
    };
    const auto names = [](const LaunchStateStore &s) {
        QStringList out;
        for (const auto &f : s.favoriteArrangement().folders) {
            out << f.name;
        }
        out.sort();
        return out;
    };

    // A global folder, created with scoping off (the top level).
    {
        LaunchStateStore store(cfg);
        store.setFavoriteArrangement({{folder(QStringLiteral("g"), QStringLiteral("Global"), true)}, {}});
        QTest::qWait(700);
    }
    // Activity A sees the global folder; add a local one.
    {
        LaunchStateStore store(cfg);
        store.setActivity(QStringLiteral("activity-A"));
        QCOMPARE(names(store), QStringList{QStringLiteral("Global")});
        store.setFavoriteArrangement(
            {{folder(QStringLiteral("g"), QStringLiteral("Global"), true), folder(QStringLiteral("a"), QStringLiteral("WorkOnly"), false)}, {}});
        QTest::qWait(700);
    }
    QVERIFY(cfg->group(QStringLiteral("Folders")).group(QStringLiteral("activity-A")).group(QStringLiteral("FavoriteFolders")).hasGroup(QStringLiteral("a")));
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

void TestLaunchStateStore::anActivityStartsWithTheGlobalOrder()
{
    // Turning per-activity folders on must not drop the arrangement the user
    // made with it off: an activity with no order of its own starts from the
    // global one, until its first edit saves its own (review 2026-12-13, C1).
    auto cfg = freshConfig();
    const QStringList order{FavoritesFolderLogic::appToken(QStringLiteral("b.desktop")),
                            FavoritesFolderLogic::folderToken(QStringLiteral("g")),
                            FavoritesFolderLogic::appToken(QStringLiteral("a.desktop"))};
    {
        LaunchStateStore store(cfg); // scoping off
        store.setFavoriteArrangement({{{QStringLiteral("g"), QStringLiteral("Global"), {QStringLiteral("c.desktop")}, true}}, order});
        QTest::qWait(700);
    }
    LaunchStateStore store(cfg);
    store.setActivity(QStringLiteral("activity-A"));
    QCOMPARE(store.favoriteArrangement().tokens, order);
}

void TestLaunchStateStore::anUnknownScopeWritesNoFolders()
{
    // Per-activity folders on, the activity manager not answered yet: an edit
    // must not land in the shared layout, and the activity's own layout wins
    // when it arrives (review 2026-12-13, C5-DS).
    auto cfg = freshConfig();
    const QStringList shared{FavoritesFolderLogic::appToken(QStringLiteral("a.desktop"))};
    const QStringList mine{FavoritesFolderLogic::appToken(QStringLiteral("m.desktop"))};
    cfg->group(QStringLiteral("General")).writeEntry(QStringLiteral("favoriteLayout"), shared);
    cfg->group(QStringLiteral("Folders")).group(QStringLiteral("act-A")).writeEntry(QStringLiteral("favoriteLayout"), mine);
    ConfigSync::now(*cfg);

    LaunchStateStore store(cfg);
    store.setScope(QString(), false);
    store.setFavoriteArrangement({{}, {FavoritesFolderLogic::appToken(QStringLiteral("edit.desktop"))}});
    QTest::qWait(700);
    QCOMPARE(cfg->group(QStringLiteral("General")).readEntry("favoriteLayout", QStringList()), shared);

    store.setScope(QStringLiteral("act-A"), true);
    QCOMPARE(store.favoriteArrangement().tokens, mine);
    QTest::qWait(700);
    QCOMPARE(cfg->group(QStringLiteral("General")).readEntry("favoriteLayout", QStringList()), shared);
    QCOMPARE(cfg->group(QStringLiteral("Folders")).group(QStringLiteral("act-A")).readEntry("favoriteLayout", QStringList()), mine);

    // Turned off before it was known: the edit was on the shared layout, and
    // saves there.
    LaunchStateStore off(cfg);
    off.setScope(QString(), false);
    const QStringList edit{FavoritesFolderLogic::appToken(QStringLiteral("e.desktop"))};
    off.setFavoriteArrangement({{}, edit});
    off.setScope(QString(), true);
    QTest::qWait(700);
    QCOMPARE(cfg->group(QStringLiteral("General")).readEntry("favoriteLayout", QStringList()), edit);
}

void TestLaunchStateStore::switchingActivitySavesTheOutgoingEdit()
{
    // A drag, then an activity switch before the debounce fires: the edit
    // saves to the activity it was made in (review 2026-12-13, C12-DS).
    auto cfg = freshConfig();
    const QStringList edit{FavoritesFolderLogic::appToken(QStringLiteral("x.desktop"))};
    LaunchStateStore store(cfg);
    store.setActivity(QStringLiteral("act-A"));
    store.setFavoriteArrangement({{}, edit});
    store.setActivity(QStringLiteral("act-B"));
    QCOMPARE(cfg->group(QStringLiteral("Folders")).group(QStringLiteral("act-A")).readEntry("favoriteLayout", QStringList()), edit);
    QVERIFY(!cfg->group(QStringLiteral("Folders")).group(QStringLiteral("act-B")).hasKey("favoriteLayout"));
}

void TestLaunchStateStore::aHideInOneLauncherReachesTheOther()
{
    // Two launchers, two config objects on one file: a hide in one shows up
    // in the other through KConfigWatcher (review 2026-12-13, C12-DS). The
    // change notification goes over the session bus: a private one only.
    if (!qEnvironmentVariableIsSet("APPGRID_TEST_PRIVATE_BUS")) {
        QSKIP("needs a session bus: run through run-with-activities.sh (private bus, throwaway home)");
    }
    auto panelConfig = freshConfig();
    auto daemonConfig = KSharedConfig::openConfig(panelConfig->name(), KConfig::NoGlobals);
    QVERIFY(panelConfig.data() != daemonConfig.data());
    LaunchStateStore panel(panelConfig);
    LaunchStateStore daemon(daemonConfig);
    QSignalSpy hiddenChanged(&daemon, &LaunchStateStore::hiddenAppsChanged);
    panel.setHiddenApps({QStringLiteral("h.desktop")});
    QTRY_COMPARE(daemon.hiddenApps(), QStringList{QStringLiteral("h.desktop")});
    QCOMPARE(hiddenChanged.count(), 1);
}

// The state file (launch counts, recents) is opened by its absolute path
// (openStateConfig), which KConfigWatcher cannot watch ("Watching absolute
// paths is not supported"): a launch in the daemon never reached a Panel
// widget's recents until it restarted. Found reading CI's warnings,
// 2026-12-14.
void TestLaunchStateStore::aLaunchInOneLauncherReachesTheOther()
{
    if (!qEnvironmentVariableIsSet("APPGRID_TEST_PRIVATE_BUS")) {
        QSKIP("needs a session bus: run through run-with-activities.sh (private bus, throwaway home)");
    }
    auto panelState = freshStateConfig();
    QVERIFY(panelState);
    auto daemonState = KSharedConfig::openConfig(panelState->name(), KConfig::NoGlobals);
    QVERIFY(panelState.data() != daemonState.data());
    LaunchStateStore panel(freshConfig(), panelState);
    LaunchStateStore daemon(freshConfig(), daemonState);
    panel.recordLaunch(QStringLiteral("a.desktop"));
    QTRY_COMPARE_WITH_TIMEOUT(daemon.recentApps(), QStringList{QStringLiteral("a.desktop")}, 5000);
}

// A removed activity's folders, dropped by one launcher, are dropped in the
// other too: the delete notifies, as every other write does (review
// 2026-12-14 second round, C11-DS). Both open the file by name, as the
// daemon and the Panel widget do, so the other hears of it through the
// notification alone.
void TestLaunchStateStore::aPruneInOneLauncherReachesTheOther()
{
    if (!qEnvironmentVariableIsSet("APPGRID_TEST_PRIVATE_BUS")) {
        QSKIP("needs a session bus: run through run-with-activities.sh (private bus, throwaway home)");
    }
    auto byName = freshConfig();
    byName->group(QStringLiteral("Folders"))
        .group(QStringLiteral("act-A"))
        .writeEntry(QStringLiteral("favoriteLayout"), QStringList{QStringLiteral("app:x.desktop")});
    byName->group(QStringLiteral("Folders"))
        .group(QStringLiteral("act-B"))
        .writeEntry(QStringLiteral("favoriteLayout"), QStringList{QStringLiteral("app:y.desktop")});
    QVERIFY(ConfigSync::now(*byName));
    // The same file by the same name, a second object, as in a second process.
    auto second = KSharedConfig::openConfig(byName->name(), KConfig::NoGlobals);
    QVERIFY(second.data() != byName.data());
    LaunchStateStore other(byName);
    LaunchStateStore pruning(second);
    pruning.pruneActivities({QStringLiteral("act-A")});
    QTRY_VERIFY_WITH_TIMEOUT(!byName->group(QStringLiteral("Folders")).hasGroup(QStringLiteral("act-B")), 5000);
    QVERIFY(byName->group(QStringLiteral("Folders")).hasGroup(QStringLiteral("act-A")));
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
    ConfigSync::now(*cfg);

    LaunchStateStore store(cfg);
    store.pruneActivities({QStringLiteral("act-A")}); // B is gone → its group is dropped
    // The store shares cfg, so the in-memory delete is visible without a reparse.
    QVERIFY(cfg->group(QStringLiteral("Folders")).hasGroup(QStringLiteral("act-A")));
    QVERIFY(!cfg->group(QStringLiteral("Folders")).hasGroup(QStringLiteral("act-B")));

    // An empty list means KActivities isn't ready — must not wipe A.
    store.pruneActivities({});
    QVERIFY(cfg->group(QStringLiteral("Folders")).hasGroup(QStringLiteral("act-A")));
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
        daemon.recordLaunch(QStringLiteral("launched.desktop"));
        // Both save when they go: the daemon first (made last, destroyed
        // first), then the panel.
    }
    panelConfig.reset();
    daemonConfig.reset();
    // Read the file itself, as a third process would.
    KConfig file(path, KConfig::SimpleConfig);
    const KConfigGroup general = file.group(QStringLiteral("General"));
    QCOMPARE(general.readEntry("hiddenApps", QStringList()), QStringList{QStringLiteral("hidden.desktop")});
    QCOMPARE(general.readEntry("recentApps", QStringList()), QStringList{QStringLiteral("launched.desktop")});
}

// A folder save deletes the folders this launcher removed, not every group it
// does not know: a folder made in the other launcher, merged in by a sync
// before this one reloaded, went with this one's next edit (review
// 2026-12-15, Z7-SO).
void TestLaunchStateStore::aFolderSaveKeepsTheOtherLaunchersFolder()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("appgridrc"));
    auto panelConfig = KSharedConfig::openConfig(path, KConfig::SimpleConfig);
    auto daemonConfig = KSharedConfig::openConfig(path, KConfig::NoGlobals);
    using FavoritesFolderLogic::Folder;
    const auto folder = [](const QString &id) {
        return Folder{id, id, {QStringLiteral("%1.desktop").arg(id)}, false};
    };
    {
        LaunchStateStore panel(panelConfig);
        {
            LaunchStateStore daemon(daemonConfig);
            daemon.setFavoriteArrangement({{folder(QStringLiteral("b"))}, {QStringLiteral("folder:b")}});
        } // the daemon saves its folder
        // The panel's copy holds the daemon's folder (a sync merged it), its
        // arrangement not yet reloaded: then the panel's own edit.
        panelConfig->reparseConfiguration();
        panel.setFavoriteArrangement({{folder(QStringLiteral("a"))}, {QStringLiteral("folder:a")}});
    }
    panelConfig.reset();
    daemonConfig.reset();
    const auto stored = [&path] {
        const KConfig file(path, KConfig::SimpleConfig);
        QStringList ids = file.group(QStringLiteral("FavoriteFolders")).groupList();
        ids.sort();
        return ids;
    };
    QCOMPARE(stored(), (QStringList{QStringLiteral("a"), QStringLiteral("b")}));
    // A folder this launcher removes still goes.
    {
        LaunchStateStore panel(KSharedConfig::openConfig(path, KConfig::SimpleConfig));
        panel.setFavoriteArrangement({{folder(QStringLiteral("b"))}, {QStringLiteral("folder:b")}});
    }
    QCOMPARE(stored(), QStringList{QStringLiteral("b")});
}

void TestLaunchStateStore::stateGoesToTheStateFile()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString configPath = dir.filePath(QStringLiteral("appgridrc"));
    const QString statePath = dir.filePath(QStringLiteral("appgridstaterc"));
    {
        LaunchStateStore store(KSharedConfig::openConfig(configPath, KConfig::SimpleConfig), KSharedConfig::openConfig(statePath, KConfig::SimpleConfig));
        store.hide(QStringLiteral("hidden.desktop"));
        store.recordLaunch(QStringLiteral("launched.desktop"));
    }
    const KConfig config(configPath, KConfig::SimpleConfig);
    const KConfig state(statePath, KConfig::SimpleConfig);
    QCOMPARE(config.group(QStringLiteral("General")).readEntry("hiddenApps", QStringList()), QStringList{QStringLiteral("hidden.desktop")});
    QVERIFY(!config.group(QStringLiteral("General")).hasKey("recentApps"));
    QVERIFY(!config.group(QStringLiteral("General")).hasKey("launchCounts"));
    QCOMPARE(state.group(QStringLiteral("General")).readEntry("recentApps", QStringList()), QStringList{QStringLiteral("launched.desktop")});
    QCOMPARE(state.group(QStringLiteral("LaunchCounts")).readEntry("launched.desktop", 0), 1);
    QVERIFY(!state.group(QStringLiteral("General")).hasKey("hiddenApps"));
}

void TestLaunchStateStore::migrateMovesStateOutOfTheConfig()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString configPath = dir.filePath(QStringLiteral("appgridrc"));
    const QString statePath = dir.filePath(QStringLiteral("appgridstaterc"));
    {
        KConfig config(configPath, KConfig::SimpleConfig);
        KConfigGroup general = config.group(QStringLiteral("General"));
        general.writeEntry("hiddenApps", QStringList{QStringLiteral("h.desktop")});
        general.writeEntry("recentApps", QStringList{QStringLiteral("old.desktop")});
        general.writeEntry("launchCounts", QStringList{QStringLiteral("old.desktop=3"), QStringLiteral("x.desktop?action=a=2")});
        // Another launcher already moved the recents, and launched since.
        KConfig state(statePath, KConfig::SimpleConfig);
        state.group(QStringLiteral("General")).writeEntry("recentApps", QStringList{QStringLiteral("new.desktop")});
    }
    LaunchStateStore store(KSharedConfig::openConfig(configPath, KConfig::SimpleConfig), KSharedConfig::openConfig(statePath, KConfig::SimpleConfig));
    QCOMPARE(store.hiddenApps(), QStringList{QStringLiteral("h.desktop")});
    QCOMPARE(store.recentApps(), QStringList{QStringLiteral("new.desktop")});
    QCOMPARE(store.book().launchCount(QStringLiteral("old.desktop")), 3);
    QCOMPARE(store.book().launchCount(QStringLiteral("x.desktop?action=a")), 2);
    const KConfig state(statePath, KConfig::SimpleConfig);
    QVERIFY(!state.group(QStringLiteral("General")).hasKey("launchCounts"));
    QCOMPARE(state.group(QStringLiteral("LaunchCounts")).readEntry("old.desktop", 0), 3);
    const KConfig config(configPath, KConfig::SimpleConfig);
    QVERIFY(!config.group(QStringLiteral("General")).hasKey("recentApps"));
    QVERIFY(!config.group(QStringLiteral("General")).hasKey("launchCounts"));
    QVERIFY(config.group(QStringLiteral("General")).hasKey("hiddenApps"));
}

// Two launcher processes (#243): one's arrangement edit is on disk at once
// - no debounce - and the other's refresh() reads it then and there, so
// its own next edit is made on it.
void TestLaunchStateStore::anEditIsSavedAtOnceAndRefreshReadsIt()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("appgridrc"));
    LaunchStateStore panel(KSharedConfig::openConfig(path, KConfig::SimpleConfig));
    LaunchStateStore daemon(KSharedConfig::openConfig(path, KConfig::NoGlobals));
    const FavoritesFolderLogic::Layout desk{{{QStringLiteral("f1"), QStringLiteral("Desk"), {QStringLiteral("a.desktop")}, false}},
                                            {QStringLiteral("folder:f1"), QStringLiteral("app:b.desktop")}};
    QSignalSpy changed(&panel, &LaunchStateStore::favoriteArrangementChanged);
    daemon.setFavoriteArrangement(desk);
    panel.refresh();
    QCOMPARE(panel.favoriteArrangement(), desk);
    QCOMPARE(changed.count(), 1);
}

// While the activity is not known yet (login, kactivitymanagerd
// restarting), an edit is held, not saved. The next edit reads the files
// again first (FavoritesStore's freshen): the held one must survive that,
// and be saved once the scope is known - it was overwritten by the file,
// and two edits right after login lost the first (review 2026-12-18).
void TestLaunchStateStore::anEditHeldWhileTheScopeIsUnknownSurvivesARefresh()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("appgridrc"));
    const FavoritesFolderLogic::Layout held{{{QStringLiteral("f1"), QStringLiteral("Held"), {QStringLiteral("a.desktop")}, false}},
                                            {QStringLiteral("folder:f1")}};
    {
        LaunchStateStore store(KSharedConfig::openConfig(path, KConfig::SimpleConfig));
        store.setScope(QString(), false);
        store.setFavoriteArrangement(held);
        store.refresh();
        QCOMPARE(store.favoriteArrangement(), held);
        store.setScope(QString(), true);
    }
    LaunchStateStore reread(KSharedConfig::openConfig(path, KConfig::SimpleConfig));
    QCOMPARE(reread.favoriteArrangement(), held);
}

void TestLaunchStateStore::migrateConvertsJsonFolders()
{
    auto cfg = freshConfig();
    cfg->group(QStringLiteral("General"))
        .writeEntry("favoriteFolders", QStringList{QStringLiteral("{\"id\":\"f5\",\"members\":[\"a.desktop\",\"b.desktop\"],\"name\":\"Old, one\"}")});
    cfg->group(QStringLiteral("General")).writeEntry("favoriteLayout", QStringList{QStringLiteral("folder:f5")});
    KConfigGroup activity = cfg->group(QStringLiteral("Folders")).group(QStringLiteral("act-A"));
    activity.writeEntry("favoriteFolders", QStringList{QStringLiteral("{\"id\":\"f6\",\"members\":[\"c.desktop\"],\"name\":\"Local\"}")});
    activity.writeEntry("favoriteLayout", QStringList{QStringLiteral("folder:f6"), QStringLiteral("folder:f5")});
    ConfigSync::now(*cfg);

    LaunchStateStore store(cfg);
    QVERIFY(!cfg->group(QStringLiteral("General")).hasKey("favoriteFolders"));
    QVERIFY(!activity.hasKey("favoriteFolders"));
    const KConfigGroup f5 = cfg->group(QStringLiteral("FavoriteFolders")).group(QStringLiteral("f5"));
    QCOMPARE(f5.readEntry("Name", QString()), QStringLiteral("Old, one"));
    QCOMPARE(f5.readEntry("Members", QStringList()), (QStringList{QStringLiteral("a.desktop"), QStringLiteral("b.desktop")}));
    QCOMPARE(store.favoriteArrangement().tokens, QStringList{QStringLiteral("folder:f5")});

    store.setActivity(QStringLiteral("act-A"));
    QCOMPARE(store.favoriteArrangement().folders.size(), 2);
    QCOMPARE(store.favoriteArrangement().tokens, (QStringList{QStringLiteral("folder:f6"), QStringLiteral("folder:f5")}));
}

// Each app's count is an entry of its own: the panel launching one app and
// the daemon another, both counts survive both saves.
void TestLaunchStateStore::launchesInTwoProcessesBothCount()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("appgridstaterc"));
    auto panelState = KSharedConfig::openConfig(path, KConfig::SimpleConfig);
    auto daemonState = KSharedConfig::openConfig(path, KConfig::NoGlobals);
    QVERIFY(panelState.data() != daemonState.data());
    {
        LaunchStateStore panel(KSharedConfig::openConfig(QString(), KConfig::SimpleConfig), panelState);
        LaunchStateStore daemon(KSharedConfig::openConfig(QString(), KConfig::SimpleConfig), daemonState);
        panel.recordLaunch(QStringLiteral("a.desktop"));
        daemon.recordLaunch(QStringLiteral("b.desktop"));
    }
    panelState.reset();
    daemonState.reset();
    const KConfig file(path, KConfig::SimpleConfig);
    QCOMPARE(file.group(QStringLiteral("LaunchCounts")).readEntry("a.desktop", 0), 1);
    QCOMPARE(file.group(QStringLiteral("LaunchCounts")).readEntry("b.desktop", 0), 1);
}

// QA 2026-12-15, QA14: the hint "swipe or Esc to go back" goes for good once
// used, into the state file, at once.
void TestLaunchStateStore::theSwipeBackHintIsLearnedForGood()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString configPath = dir.filePath(QStringLiteral("appgridrc"));
    const QString statePath = dir.filePath(QStringLiteral("appgridstaterc"));
    {
        LaunchStateStore store(KSharedConfig::openConfig(configPath, KConfig::SimpleConfig), KSharedConfig::openConfig(statePath, KConfig::SimpleConfig));
        QVERIFY(!store.swipeBackLearned());
        QSignalSpy learned(&store, &LaunchStateStore::swipeBackLearnedChanged);
        store.learnSwipeBack();
        store.learnSwipeBack();
        QVERIFY(store.swipeBackLearned());
        QCOMPARE(learned.count(), 1);
        // On disk before the store goes: not left to the debounced save.
        const KConfig state(statePath, KConfig::SimpleConfig);
        QVERIFY(state.group(QStringLiteral("General")).readEntry("SwipeBackLearned", false));
    }
    LaunchStateStore again(KSharedConfig::openConfig(configPath, KConfig::SimpleConfig), KSharedConfig::openConfig(statePath, KConfig::SimpleConfig));
    QVERIFY(again.swipeBackLearned());
}

void TestLaunchStateStore::theSwipeBackHintIsLearnedInEveryLauncher()
{
    if (!qEnvironmentVariableIsSet("APPGRID_TEST_PRIVATE_BUS")) {
        QSKIP("needs a session bus: run through run-with-activities.sh (private bus, throwaway home)");
    }
    auto panelState = freshStateConfig();
    QVERIFY(panelState);
    auto daemonState = KSharedConfig::openConfig(panelState->name(), KConfig::NoGlobals);
    LaunchStateStore panel(freshConfig(), panelState);
    LaunchStateStore daemon(freshConfig(), daemonState);
    QVERIFY(!daemon.swipeBackLearned());
    QSignalSpy learned(&daemon, &LaunchStateStore::swipeBackLearnedChanged);
    panel.learnSwipeBack();
    QTRY_VERIFY_WITH_TIMEOUT(daemon.swipeBackLearned(), 5000);
    QCOMPARE(learned.count(), 1);
}

QTEST_MAIN(TestLaunchStateStore)
#include "test_launchstatestore.moc"
