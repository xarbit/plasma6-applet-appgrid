/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    The upgrades, end to end, in the order they really run: the launcher
    starts (its store migrates on load, it tidies appgridrc), then a 1.9
    applet hands its config over (AppletMigration, as the plasmoid does on
    completion), then the launcher restarts. From 1.9.x, from a 2.0
    pre-release, and from 2.0 to 2.0 (nothing to do: nothing may change). Real AppGridController, real file locations; runs through
    run-with-activities.sh (private bus, throwaway XDG home).
*/

#include "appgridconfig.h"
#include "appgridcontroller.h"
#include "appletmigration.h"
#include "configsync.h"
#include "favoritesgroupedmodel.h"
#include "launchstatestore.h"

#include <KConfig>
#include <KConfigGroup>
#include <KSharedConfig>
#include <KSycoca>
#include <PlasmaActivities/Consumer>
#include <QDir>
#include <QFile>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>

namespace
{
// How long the app list may take to load: KSycoca builds its database in the
// test's throwaway home first, which a busy CI runner takes seconds over.
constexpr int kAppListLoadsMs = 30000;

QString configFile(const QString &name)
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + QLatin1Char('/') + name;
}
QString stateFile(const QString &name)
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericStateLocation) + QLatin1Char('/') + name;
}
QString rc()
{
    return configFile(QStringLiteral("appgridrc"));
}
QString staterc()
{
    return stateFile(QStringLiteral("appgridstaterc"));
}
KConfigGroup general(KConfig &config)
{
    return config.group(QStringLiteral("General"));
}
// What the plasmoid does on completion (AppGridPlugin::migrateConfigToStandalone).
void appletHandsOver(const KConfigGroup &applet)
{
    KConfig appgridrc(QStringLiteral("appgridrc"));
    KConfig state(QStringLiteral("appgridstaterc"), KConfig::SimpleConfig, QStandardPaths::GenericStateLocation);
    AppletMigration::copySettingsToStandalone(applet, appgridrc, state);
}
}

class TestUpgrade : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase()
    {
        if (!qEnvironmentVariableIsSet("APPGRID_TEST_PRIVATE_BUS")) {
            QSKIP("talks to kactivitymanagerd: run through run-with-activities.sh");
        }
        QVERIFY(QDir().mkpath(QStandardPaths::writableLocation(QStandardPaths::GenericStateLocation)));
        // Apps of its own, in the throwaway home: the new-apps tracker
        // ignores an empty app list (an app list still loading), and a CI
        // container may have no app installed at all - there the [NewApps]
        // state these tests check was never written (CI, 2026-12-14).
        const QString applications = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + QStringLiteral("/applications");
        QVERIFY(QDir().mkpath(applications));
        // And a menu that lists them: the app list is the menu's, and a CI
        // container has no applications.menu either - Plasma's is
        // plasma-applications.menu, found through XDG_MENU_PREFIX, which no
        // session sets there. Both names, so the prefix does not matter.
        const QString menus = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + QStringLiteral("/menus");
        QVERIFY(QDir().mkpath(menus));
        for (const char *name : {"applications.menu", "plasma-applications.menu"}) {
            QFile menu(menus + QLatin1Char('/') + QLatin1String(name));
            QVERIFY(menu.open(QIODevice::WriteOnly | QIODevice::Truncate));
            menu.write(
                "<!DOCTYPE Menu PUBLIC \"-//freedesktop//DTD Menu 1.0//EN\" \"http://www.freedesktop.org/standards/menu-spec/1.0/menu.dtd\">\n"
                "<Menu><Name>Applications</Name><DefaultAppDirs/><DefaultDirectoryDirs/><Include><All/></Include></Menu>\n");
        }
        for (const char *id : {"upgrade-a.desktop", "upgrade-b.desktop"}) {
            QFile file(applications + QLatin1Char('/') + QLatin1String(id));
            QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
            file.write(QByteArray("[Desktop Entry]\nType=Application\nName=") + id + "\nExec=true\n");
        }
        KSycoca::self()->ensureCacheValid();
    }

    // Every test starts from a machine AppGrid never ran on.
    void init()
    {
        for (const QString &path : {rc(), staterc(), configFile(QStringLiteral("appgridstaterc"))}) {
            QFile::remove(path);
        }
        KSharedConfig::openConfig(QStringLiteral("appgridrc"))->reparseConfiguration();
        KSharedConfig::openStateConfig(QStringLiteral("appgridstaterc"))->reparseConfiguration();
    }

    // Review 2026-12-14 (second round), C1-MI: the 2.0 daemon ran first and
    // counted a launch; the 1.9 counts still arrive, added to its own.
    void from19AfterTheDaemonCounted()
    {
        {
            KConfig state(staterc(), KConfig::SimpleConfig);
            KConfigGroup counts = state.group(QStringLiteral("LaunchCounts"));
            counts.writeEntry("a.desktop", 1);
            counts.writeEntry("r.desktop", 2);
            QVERIFY(ConfigSync::now(state));
        }
        KSharedConfig::openStateConfig(QStringLiteral("appgridstaterc"))->reparseConfiguration();
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        KConfig appletrc(dir.filePath(QStringLiteral("appletrc")), KConfig::SimpleConfig);
        KConfigGroup applet = general(appletrc);
        applet.writeEntry("launchCounts", QStringList{QStringLiteral("r.desktop=5"), QStringLiteral("old.desktop=9")});

        AppGridController controller;
        appletHandsOver(applet);
        KConfig state(staterc(), KConfig::SimpleConfig);
        const KConfigGroup counts = state.group(QStringLiteral("LaunchCounts"));
        QCOMPARE(counts.readEntry("old.desktop", 0), 9);
        QCOMPARE(counts.readEntry("r.desktop", 0), 7);
        QCOMPARE(counts.readEntry("a.desktop", 0), 1);
    }

    void from19()
    {
        // 1.9 kept everything in the applet's own config.
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        KConfig appletrc(dir.filePath(QStringLiteral("appletrc")), KConfig::SimpleConfig);
        KConfigGroup applet = general(appletrc);
        applet.writeEntry("gridColumns", 7);
        applet.writeEntry("startWithFavorites", true);
        applet.writeEntry("hiddenApps", QStringList{QStringLiteral("h.desktop")});
        applet.writeEntry("recentApps", QStringList{QStringLiteral("r.desktop")});
        applet.writeEntry("launchCounts", QStringList{QStringLiteral("r.desktop=5")});
        applet.writeEntry("knownApps", QStringList{QStringLiteral("r.desktop")});
        applet.writeEntry("dimBackground", true);
        applet.writeEntry("powerButtonsMigrated", true);

        {
            AppGridController controller;
            LaunchStateStore *store = controller.launchState();
            QVERIFY(store->hiddenApps().isEmpty());
            appletHandsOver(applet);

            // On disk at once: settings and hidden apps in appgridrc, the
            // usage in the state file, the dead 1.9 keys nowhere.
            KConfig config(rc(), KConfig::SimpleConfig);
            KConfig state(staterc(), KConfig::SimpleConfig);
            QCOMPARE(general(config).readEntry("gridColumns", 0), 7);
            // "Start with favorites" carried over as the start tab (#222).
            QCOMPARE(general(config).readEntry("startTab", 0), 1);
            QVERIFY(!general(config).hasKey("startWithFavorites"));
            QCOMPARE(general(config).readEntry("hiddenApps", QStringList()), QStringList{QStringLiteral("h.desktop")});
            for (const char *gone : {"recentApps", "launchCounts", "knownApps", "dimBackground", "powerButtonsMigrated"}) {
                QVERIFY2(!general(config).hasKey(gone), gone);
            }
            QCOMPARE(general(state).readEntry("recentApps", QStringList()), QStringList{QStringLiteral("r.desktop")});
            QCOMPARE(state.group(QStringLiteral("LaunchCounts")).readEntry("r.desktop", 0), 5);

            // And the running launcher took it in, without a restart.
            QTRY_COMPARE(store->hiddenApps(), QStringList{QStringLiteral("h.desktop")});
            QTRY_COMPARE(store->book().launchCount(QStringLiteral("r.desktop")), 5);

            // The user unhides everything and makes a folder.
            store->setHiddenApps({});
            FavoritesGroupedModel *grouped = controller.favoritesGroupedModel();
            grouped->store()->setMembers({QStringLiteral("a.desktop"), QStringLiteral("b.desktop")});
            grouped->createFolderFromMembers({QStringLiteral("a.desktop"), QStringLiteral("b.desktop")}, QStringLiteral("Mine"));
        }

        // Restart: the applet hands over again (it does on every start). The
        // emptied list stays empty, the folder is there, in its own group.
        AppGridController controller;
        appletHandsOver(applet);
        QTest::qWait(200);
        QVERIFY(controller.launchState()->hiddenApps().isEmpty());
        const auto folders = controller.launchState()->favoriteArrangement().folders;
        QCOMPARE(folders.size(), 1);
        QCOMPARE(folders.first().name, QStringLiteral("Mine"));
        KConfig config(rc(), KConfig::SimpleConfig);
        QCOMPARE(config.group(QStringLiteral("FavoriteFolders")).group(folders.first().id).readEntry("Members", QStringList()),
                 (QStringList{QStringLiteral("a.desktop"), QStringLiteral("b.desktop")}));
    }

    void from20PreRelease()
    {
        // What a 2.0 pre-release left: folders as JSON strings (top level and
        // per activity), the usage in appgridrc, the new-app baseline in
        // ~/.config, a stale [NewApps] in appgridrc; the 1.9 hand-over done.
        {
            KConfig config(rc(), KConfig::SimpleConfig);
            KConfigGroup g = general(config);
            g.writeEntry("gridColumns", 6);
            g.writeEntry("hiddenApps", QStringList{QStringLiteral("h.desktop")});
            g.writeEntry("recentApps", QStringList{QStringLiteral("r.desktop")});
            g.writeEntry("launchCounts", QStringList{QStringLiteral("r.desktop=5")});
            g.writeEntry("favoriteFolders", QStringList{QStringLiteral("{\"id\":\"f5\",\"members\":[\"a.desktop\"],\"name\":\"Old, one\"}")});
            g.writeEntry("favoriteLayout", QStringList{QStringLiteral("app:b.desktop"), QStringLiteral("folder:f5")});
            g.writeEntry("customHeaderActions",
                         QStringList{QStringLiteral("{\"command\":\"ls -a\",\"id\":\"custom-1\",\"label\":\"List, all\",\"placement\":\"bar\"}")});
            KConfigGroup activity = config.group(QStringLiteral("Folders")).group(QStringLiteral("act-A"));
            activity.writeEntry("favoriteFolders", QStringList{QStringLiteral("{\"id\":\"f6\",\"members\":[\"c.desktop\"],\"name\":\"Local\"}")});
            activity.writeEntry("favoriteLayout", QStringList{QStringLiteral("folder:f6")});
            config.group(QStringLiteral("NewApps")).writeEntry("installedApps", QStringList{QStringLiteral("stale")});
            config.group(QStringLiteral("Migration")).writeEntry("fromPlasmoid", true);
            QVERIFY(ConfigSync::now(config));
            KConfig oldState(configFile(QStringLiteral("appgridstaterc")), KConfig::SimpleConfig);
            oldState.group(QStringLiteral("NewApps")).writeEntry("installedApps", QStringList{QStringLiteral("x.desktop")});
            // The new-app dates of a pre-release: one "id=date" list.
            oldState.group(QStringLiteral("NewApps"))
                .writeEntry("firstSeen", QStringList{QStringLiteral("x.desktop=") + QDate::currentDate().toString(Qt::ISODate)});
            QVERIFY(ConfigSync::now(oldState));
        }
        KSharedConfig::openConfig(QStringLiteral("appgridrc"))->reparseConfiguration();

        AppGridController controller;
        AppGridConfig settings; // as the daemon opens its settings
        // A 1.9 applet still around hands over nothing: that was done.
        KConfig appletrc(QString(), KConfig::SimpleConfig);
        general(appletrc).writeEntry("hiddenApps", QStringList{QStringLiteral("other.desktop")});
        appletHandsOver(general(appletrc));

        const LaunchStateStore *store = controller.launchState();
        QCOMPARE(store->hiddenApps(), QStringList{QStringLiteral("h.desktop")});
        QCOMPARE(store->book().launchCount(QStringLiteral("r.desktop")), 5);
        QCOMPARE(store->favoriteArrangement().tokens, (QStringList{QStringLiteral("app:b.desktop"), QStringLiteral("folder:f5")}));
        QCOMPARE(controller.favoritesGroupedModel()->layout().folders.first().name, QStringLiteral("Old, one"));
        QCOMPARE(settings.customHeaderActions().size(), 1);
        QCOMPARE(settings.customHeaderActions().first().toMap().value(QStringLiteral("label")).toString(), QStringLiteral("List, all"));

        KConfig config(rc(), KConfig::SimpleConfig);
        QCOMPARE(general(config).readEntry("gridColumns", 0), 6);
        for (const char *gone : {"favoriteFolders", "recentApps", "launchCounts"}) {
            QVERIFY2(!general(config).hasKey(gone), gone);
        }
        QVERIFY(!config.hasGroup(QStringLiteral("NewApps")));
        QCOMPARE(general(config).readEntry("customHeaderActions", QStringList()), QStringList{QStringLiteral("custom-1")});
        QCOMPARE(config.group(QStringLiteral("CustomHeaderActions")).group(QStringLiteral("custom-1")).readEntry("Command", QString()),
                 QStringLiteral("ls -a"));
        QCOMPARE(config.group(QStringLiteral("FavoriteFolders")).group(QStringLiteral("f5")).readEntry("Members", QStringList()),
                 QStringList{QStringLiteral("a.desktop")});
        const KConfigGroup activity = config.group(QStringLiteral("Folders")).group(QStringLiteral("act-A"));
        QVERIFY(!activity.hasKey("favoriteFolders"));
        QCOMPARE(activity.group(QStringLiteral("FavoriteFolders")).group(QStringLiteral("f6")).readEntry("Name", QString()), QStringLiteral("Local"));

        KConfig state(staterc(), KConfig::SimpleConfig);
        QCOMPARE(state.group(QStringLiteral("LaunchCounts")).readEntry("r.desktop", 0), 5);
        QVERIFY(!general(state).hasKey("launchCounts"));
        QCOMPARE(state.group(QStringLiteral("NewApps")).readEntry("installedApps", QStringList()).isEmpty(), false);
        QVERIFY(!QFile::exists(configFile(QStringLiteral("appgridstaterc"))));
        // Once the app list is in, the dates' list is [NewApps][FirstSeen]
        // (review 2026-12-14, A3-DS). x.desktop is not installed here, so
        // it drops out; the apps the baseline lacks come in as new.
        // The app list loads asynchronously, after KSycoca has built its
        // database in this throwaway home: seconds on a slow CI runner.
        QTRY_VERIFY_WITH_TIMEOUT(!KConfig(staterc(), KConfig::SimpleConfig).group(QStringLiteral("NewApps")).hasKey("firstSeen"), kAppListLoadsMs);
        const KConfig migrated(staterc(), KConfig::SimpleConfig);
        const KConfigGroup dates = migrated.group(QStringLiteral("NewApps")).group(QStringLiteral("FirstSeen"));
        QVERIFY(!dates.keyList().isEmpty());
        QVERIFY(!dates.hasKey("x.desktop"));
    }

    void from20()
    {
        // A 2.0 that has run: everything already where it lives, with a
        // folder of the current activity (a real one: the launcher drops the
        // groups of activities that no longer exist).
        KActivities::Consumer activities;
        QTRY_COMPARE(activities.serviceStatus(), KActivities::Consumer::Running);
        QTRY_VERIFY(!activities.currentActivity().isEmpty());
        const QString activity = activities.currentActivity();
        {
            KConfig config(rc(), KConfig::SimpleConfig);
            KConfigGroup g = general(config);
            g.writeEntry("gridColumns", 6);
            g.writeEntry("hiddenApps", QStringList{QStringLiteral("h.desktop")});
            g.writeEntry("favoriteLayout", QStringList{QStringLiteral("app:b.desktop"), QStringLiteral("folder:f-1")});
            KConfigGroup folder = config.group(QStringLiteral("FavoriteFolders")).group(QStringLiteral("f-1"));
            folder.writeEntry("Name", QStringLiteral("Games, and more"));
            folder.writeEntry("Members", QStringList{QStringLiteral("a.desktop")});
            KConfigGroup local = config.group(QStringLiteral("Folders")).group(activity);
            local.writeEntry("favoriteLayout", QStringList{QStringLiteral("folder:f-2")});
            local.group(QStringLiteral("FavoriteFolders")).group(QStringLiteral("f-2")).writeEntry("Name", QStringLiteral("Local"));
            g.writeEntry("customHeaderActions", QStringList{QStringLiteral("custom-1")});
            KConfigGroup custom = config.group(QStringLiteral("CustomHeaderActions")).group(QStringLiteral("custom-1"));
            custom.writeEntry("Label", QStringLiteral("List, all"));
            custom.writeEntry("Icon", QStringLiteral("view-list"));
            custom.writeEntry("Command", QStringLiteral("ls -a"));
            custom.writeEntry("RunInTerminal", true);
            custom.writeEntry("Placement", QStringLiteral("bar"));
            config.group(QStringLiteral("Migration")).writeEntry("fromPlasmoid", true);
            QVERIFY(ConfigSync::now(config));
            KConfig state(staterc(), KConfig::SimpleConfig);
            state.group(QStringLiteral("LaunchCounts")).writeEntry("r.desktop", 5);
            QVERIFY(ConfigSync::now(state));
        }
        KSharedConfig::openConfig(QStringLiteral("appgridrc"))->reparseConfiguration();
        KSharedConfig::openStateConfig(QStringLiteral("appgridstaterc"))->reparseConfiguration();
        const auto read = [](const QString &path) {
            QFile f(path);
            return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
        };
        const QByteArray configBefore = read(rc());
        QVERIFY(!configBefore.isEmpty());

        // Two starts, each with an applet handing over (it does every time).
        for (int start = 0; start < 2; ++start) {
            AppGridController controller;
            AppGridConfig settings;
            KConfig appletrc(QString(), KConfig::SimpleConfig);
            general(appletrc).writeEntry("hiddenApps", QStringList{QStringLiteral("other.desktop")});
            general(appletrc).writeEntry("gridColumns", 9);
            appletHandsOver(general(appletrc));
            // The app list loads (KSycoca builds its database first: seconds
            // on a slow CI runner) and the tracker writes it; then the
            // watchers fire.
            QTRY_VERIFY_WITH_TIMEOUT(
                !KConfig(staterc(), KConfig::SimpleConfig).group(QStringLiteral("NewApps")).readEntry("installedApps", QStringList()).isEmpty(),
                kAppListLoadsMs);
            QTest::qWait(1000);

            const LaunchStateStore *store = controller.launchState();
            QCOMPARE(store->hiddenApps(), QStringList{QStringLiteral("h.desktop")});
            QCOMPARE(store->book().launchCount(QStringLiteral("r.desktop")), 5);
            QCOMPARE(store->favoriteArrangement().tokens, (QStringList{QStringLiteral("app:b.desktop"), QStringLiteral("folder:f-1")}));
            QCOMPARE(store->favoriteArrangement().folders.first().name, QStringLiteral("Games, and more"));
            QCOMPARE(settings.customHeaderActions().size(), 1);
            QCOMPARE(settings.customHeaderActions().first().toMap().value(QStringLiteral("runInTerminal")).toBool(), true);
        }

        // Nothing was migrated, so nothing was written.
        QCOMPARE(read(rc()), configBefore);
        KConfig state(staterc(), KConfig::SimpleConfig);
        QCOMPARE(state.group(QStringLiteral("LaunchCounts")).readEntry("r.desktop", 0), 5);
        QVERIFY(!general(state).hasKey("launchCounts"));
        QVERIFY(!general(state).hasKey("hiddenApps"));
        // The new-app dates stay in their group: no list comes back.
        QVERIFY(!state.group(QStringLiteral("NewApps")).hasKey("firstSeen"));
        QVERIFY(!state.group(QStringLiteral("NewApps")).readEntry("installedApps", QStringList()).isEmpty());
    }
};

QTEST_MAIN(TestUpgrade)
#include "test_upgrade.moc"
