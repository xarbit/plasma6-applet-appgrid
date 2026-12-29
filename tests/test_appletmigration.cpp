/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    AppletMigration: a 1.9 applet's settings and hidden apps move to
    appgridrc once and only once, each only where it is missing.
    Also the flags a plasmoid starts the daemon with on its own behalf.
*/

#include "state/appletmigration.h"
#include "system/standaloneclient.h"

#include <KConfig>
#include <KConfigGroup>

#include <QTemporaryDir>
#include <QTest>

class TestAppletMigration : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void settingsCopyOnce()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        KConfig applet(dir.filePath(QStringLiteral("appletrc")), KConfig::SimpleConfig);
        KConfigGroup general = applet.group(QStringLiteral("General"));
        general.writeEntry("gridColumns", 7);

        KConfig appgridrc(dir.filePath(QStringLiteral("appgridrc")), KConfig::SimpleConfig);
        AppletMigration::copySettingsToStandalone({{QStringLiteral("dev.xarbit.appgrid.launcher"), general, true}}, appgridrc);
        QCOMPARE(appgridrc.group(QStringLiteral("General")).readEntry("gridColumns", 0), 7);

        // A later change in the applet no longer reaches the daemon.
        general.writeEntry("gridColumns", 3);
        AppletMigration::copySettingsToStandalone({{QStringLiteral("dev.xarbit.appgrid.launcher"), general, true}}, appgridrc);
        QCOMPARE(appgridrc.group(QStringLiteral("General")).readEntry("gridColumns", 0), 7);
    }

    // The daemon ran first and the user set something there: the applet's
    // hand-over fills only what is not set. A list holding a comma comes
    // over as the same list.
    void theDaemonsOwnSettingsStay()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        KConfig applet(dir.filePath(QStringLiteral("appletrc")), KConfig::SimpleConfig);
        KConfigGroup general = applet.group(QStringLiteral("General"));
        general.writeEntry("gridColumns", 7);
        const QStringList actions{QStringLiteral("a,b"), QStringLiteral("c\\d")};
        general.writeEntry("headerActions", actions);
        general.writeEntry("menuLabel", QStringLiteral("Apps"));

        KConfig appgridrc(dir.filePath(QStringLiteral("appgridrc")), KConfig::SimpleConfig);
        appgridrc.group(QStringLiteral("General")).writeEntry("gridColumns", 9);
        AppletMigration::copySettingsToStandalone({{QStringLiteral("dev.xarbit.appgrid.launcher"), general, true}}, appgridrc);

        KConfig reread(dir.filePath(QStringLiteral("appgridrc")), KConfig::SimpleConfig);
        QCOMPARE(reread.group(QStringLiteral("General")).readEntry("gridColumns", 0), 9);
        // The panel button stays in the widget's config.
        QVERIFY(!reread.group(QStringLiteral("General")).hasKey("menuLabel"));
        QCOMPARE(reread.group(QStringLiteral("General")).readEntry("headerActions", QStringList()), actions);
    }

    // 1.9 kept the hidden apps in the applet: they go to appgridrc. The daemon
    // may have run first and hidden an app: the 1.9 list joins it. 1.9's
    // recents and launch counts are not taken, nor written anywhere:
    // KActivities has those launches (#242).
    void hiddenAppsComeAlongNotTheUsage()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        KConfig applet(dir.filePath(QStringLiteral("appletrc")), KConfig::SimpleConfig);
        KConfigGroup general = applet.group(QStringLiteral("General"));
        general.writeEntry("hiddenApps", QStringList{QStringLiteral("h.desktop")});
        general.writeEntry("recentApps", QStringList{QStringLiteral("old.desktop")});
        general.writeEntry("launchCounts", QStringList{QStringLiteral("old.desktop=9")});

        KConfig appgridrc(dir.filePath(QStringLiteral("appgridrc")), KConfig::SimpleConfig);
        appgridrc.group(QStringLiteral("General")).writeEntry("hiddenApps", QStringList{QStringLiteral("newly-hidden.desktop")});

        AppletMigration::copySettingsToStandalone({{QStringLiteral("dev.xarbit.appgrid.launcher"), general, true}}, appgridrc);
        const KConfigGroup config = appgridrc.group(QStringLiteral("General"));
        QCOMPARE(config.readEntry("hiddenApps", QStringList()), (QStringList{QStringLiteral("newly-hidden.desktop"), QStringLiteral("h.desktop")}));
        QVERIFY(!config.hasKey("recentApps"));
        QVERIFY(!config.hasKey("launchCounts"));
        QVERIFY(!appgridrc.hasGroup(QStringLiteral("LaunchCounts")));
    }

    // 1.9 kept the hidden apps per widget: a user of both variants keeps both
    // widgets'. The settings are the first widget's.
    void everyWidgetsHiddenAppsComeAlong()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        KConfig applets(dir.filePath(QStringLiteral("appletsrc")), KConfig::SimpleConfig);
        KConfigGroup center = applets.group(QStringLiteral("Center"));
        center.writeEntry("hiddenApps", QStringList{QStringLiteral("a.desktop")});
        center.writeEntry("gridColumns", 6);
        KConfigGroup panel = applets.group(QStringLiteral("Panel"));
        panel.writeEntry("hiddenApps", QStringList{QStringLiteral("b.desktop")});
        panel.writeEntry("gridColumns", 9);

        KConfig appgridrc(dir.filePath(QStringLiteral("appgridrc")), KConfig::SimpleConfig);
        AppletMigration::copySettingsToStandalone(
            {{QStringLiteral("dev.xarbit.appgrid.launcher"), center, true}, {QStringLiteral("dev.xarbit.appgrid.panel"), panel, false}},
            appgridrc);
        const KConfigGroup config = appgridrc.group(QStringLiteral("General"));
        QCOMPARE(config.readEntry("hiddenApps", QStringList()), (QStringList{QStringLiteral("a.desktop"), QStringLiteral("b.desktop")}));
        QCOMPARE(config.readEntry("gridColumns", 0), 6);
    }

    // The widgets kept what 1.9 wrote, 2.0 never reads, after the
    // migration: those keys go from every widget too. What a migration run
    // again needs stays: the settings, the hidden apps, the panel button,
    // the 1.7 favourites and their "ported" flag. And 1.9's own migration
    // flags, or back on 1.9 it would reset the popup's header actions.
    void theWidgetsDropWhatNothingReads()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        KConfig applets(dir.filePath(QStringLiteral("appletsrc")), KConfig::SimpleConfig);
        KConfigGroup center = applets.group(QStringLiteral("Center"));
        center.writeEntry("gridColumns", 7);
        center.writeEntry("startWithFavorites", true);
        center.writeEntry("hiddenApps", QStringList{QStringLiteral("h.desktop")});
        center.writeEntry("favoriteApps", QStringList{QStringLiteral("f.desktop")});
        center.writeEntry("favoritesPortedToKAstats", true);
        center.writeEntry("knownApps", QStringList{QStringLiteral("k.desktop")});
        center.writeEntry("openAnimation", 1);
        center.writeEntry("recentApps", QStringList{QStringLiteral("r.desktop")});
        center.writeEntry("launchCounts", QStringList{QStringLiteral("r.desktop=2")});
        KConfigGroup panel = applets.group(QStringLiteral("Panel"));
        panel.writeEntry("customButtonImage", QStringLiteral("kde"));
        panel.writeEntry("useSystemCategories", true);
        panel.writeEntry("iconMigratedFrom17", true);
        panel.writeEntry("headerActionsMigrated", true);
        panel.writeEntry("powerButtonOrder", QStringList{QStringLiteral("lock")});

        KConfig appgridrc(dir.filePath(QStringLiteral("appgridrc")), KConfig::SimpleConfig);
        AppletMigration::copySettingsToStandalone(
            {{QStringLiteral("dev.xarbit.appgrid.launcher"), center, true}, {QStringLiteral("dev.xarbit.appgrid.panel"), panel, false}},
            appgridrc);

        for (const char *gone : {"knownApps", "openAnimation", "recentApps", "launchCounts"}) {
            QVERIFY2(!center.hasKey(gone), gone);
        }
        QVERIFY(!panel.hasKey("useSystemCategories"));
        QVERIFY(!panel.hasKey("powerButtonOrder"));
        QVERIFY(panel.readEntry("iconMigratedFrom17", false));
        QVERIFY(panel.readEntry("headerActionsMigrated", false));
        QCOMPARE(center.readEntry("gridColumns", 0), 7);
        QVERIFY(center.readEntry("startWithFavorites", false));
        QCOMPARE(center.readEntry("hiddenApps", QStringList()), QStringList{QStringLiteral("h.desktop")});
        QCOMPARE(center.readEntry("favoriteApps", QStringList()), QStringList{QStringLiteral("f.desktop")});
        QVERIFY(center.readEntry("favoritesPortedToKAstats", false));
        QCOMPARE(panel.readEntry("customButtonImage", QString()), QStringLiteral("kde"));
        // And appgridrc got the settings, without the dead keys.
        const KConfigGroup config = appgridrc.group(QStringLiteral("General"));
        QCOMPARE(config.readEntry("gridColumns", 0), 7);
        QCOMPARE(config.readEntry("startTab", 0), 1);
        QVERIFY(!config.hasKey("knownApps"));
    }

    // 2.0's update script puts the launcher widget in place of the 1.9 one
    // (its plugin id changed), and the new widget may migrate before the
    // script copied the old one's settings over: the settings come from the
    // old widget then. A widget with settings of its own keeps them.
    void aNewWidgetTakesTheReplacedOnesSettings()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        KConfig applets(dir.filePath(QStringLiteral("appletsrc")), KConfig::SimpleConfig);
        KConfigGroup fresh = applets.group(QStringLiteral("New"));
        fresh.writeEntry("icon", QStringLiteral("start-here")); // a button key is no setting
        KConfigGroup old = applets.group(QStringLiteral("Old"));
        old.writeEntry("gridColumns", 7);
        old.writeEntry("hiddenApps", QStringList{QStringLiteral("a.desktop")});

        KConfig appgridrc(dir.filePath(QStringLiteral("appgridrc")), KConfig::SimpleConfig);
        AppletMigration::copySettingsToStandalone(
            {{QStringLiteral("dev.xarbit.appgrid.launcher"), fresh, true}, {QStringLiteral("dev.xarbit.appgrid"), old, false}},
            appgridrc);
        const KConfigGroup config = appgridrc.group(QStringLiteral("General"));
        QCOMPARE(config.readEntry("gridColumns", 0), 7);
        QCOMPARE(config.readEntry("hiddenApps", QStringList()), QStringList{QStringLiteral("a.desktop")});
        QVERIFY(!config.hasKey("icon"));

        KConfig other(dir.filePath(QStringLiteral("otherrc")), KConfig::SimpleConfig);
        KConfigGroup own = applets.group(QStringLiteral("Own"));
        own.writeEntry("gridColumns", 5);
        AppletMigration::copySettingsToStandalone(
            {{QStringLiteral("dev.xarbit.appgrid.launcher"), own, true}, {QStringLiteral("dev.xarbit.appgrid.launcher"), old, false}},
            other);
        QCOMPARE(other.group(QStringLiteral("General")).readEntry("gridColumns", 0), 5);
    }

    // 1.7's favourites (in the widget, not ported yet) are handed on to
    // FavoritesFeature, each once, the launcher's first. One widget that 1.8
    // or 1.9 ported already: KActivities has the list, and another widget's
    // old one is left - it would bring back favourites removed since (owner,
    // 2026-12-23).
    void unportedFavouritesAreHandedOn()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        KConfig applets(dir.filePath(QStringLiteral("appletsrc")), KConfig::SimpleConfig);
        KConfigGroup launcher = applets.group(QStringLiteral("Launcher"));
        launcher.writeEntry("favoriteApps", QStringList{QStringLiteral("a.desktop"), QStringLiteral("b.desktop")});
        KConfigGroup popup = applets.group(QStringLiteral("Popup"));
        popup.writeEntry("favoriteApps", QStringList{QStringLiteral("b.desktop"), QStringLiteral("c.desktop")});
        KConfigGroup ported = applets.group(QStringLiteral("Ported"));
        ported.writeEntry("favoriteApps", QStringList{QStringLiteral("d.desktop")});
        ported.writeEntry("favoritesPortedToKAstats", true);

        KConfig appgridrc(dir.filePath(QStringLiteral("appgridrc")), KConfig::SimpleConfig);
        AppletMigration::copySettingsToStandalone(
            {{QStringLiteral("dev.xarbit.appgrid.panel"), popup, true}, {QStringLiteral("dev.xarbit.appgrid"), launcher, false}},
            appgridrc);
        QCOMPARE(appgridrc.group(QStringLiteral("Migration")).readEntry("FavoritesOf17", QStringList()),
                 (QStringList{QStringLiteral("a.desktop"), QStringLiteral("b.desktop"), QStringLiteral("c.desktop")}));
        QVERIFY(!appgridrc.group(QStringLiteral("General")).hasKey("favoriteApps"));
        // Each widget says it is done, as 1.8 and 1.9 did: run again (its
        // appgridrc removed), the old list does not come back.
        QVERIFY(launcher.readEntry("favoritesPortedToKAstats", false));
        QVERIFY(popup.readEntry("favoritesPortedToKAstats", false));
        KConfig again(dir.filePath(QStringLiteral("again")), KConfig::SimpleConfig);
        AppletMigration::copySettingsToStandalone({{QStringLiteral("dev.xarbit.appgrid.launcher"), launcher, true}}, again);
        QVERIFY(!again.group(QStringLiteral("Migration")).hasKey("FavoritesOf17"));

        KConfig none(dir.filePath(QStringLiteral("none")), KConfig::SimpleConfig);
        AppletMigration::copySettingsToStandalone(
            {{QStringLiteral("dev.xarbit.appgrid.launcher"), launcher, true}, {QStringLiteral("dev.xarbit.appgrid.panel"), ported, false}},
            none);
        QVERIFY(!none.group(QStringLiteral("Migration")).hasKey("FavoritesOf17"));
    }

    // Two 1.9 widgets with settings of their own: the centred launcher's are
    // the ones, whichever runs this - the popup loads first, and its won
    // (owner, 2026-12-23). The 1.9 launcher widget, a placeholder under its
    // old id, before the new one put in its place; a popup's only alone.
    void theLaunchersSettingsComeBeforeThePopups()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        KConfig applets(dir.filePath(QStringLiteral("appletsrc")), KConfig::SimpleConfig);
        KConfigGroup popup = applets.group(QStringLiteral("Popup"));
        popup.writeEntry("gridColumns", 4);
        KConfigGroup old = applets.group(QStringLiteral("Old"));
        old.writeEntry("gridColumns", 7);
        KConfigGroup fresh = applets.group(QStringLiteral("New"));
        fresh.writeEntry("icon", QStringLiteral("start-here"));

        KConfig byPopup(dir.filePath(QStringLiteral("bypopup")), KConfig::SimpleConfig);
        AppletMigration::copySettingsToStandalone({{QStringLiteral("dev.xarbit.appgrid.panel"), popup, true},
                                                   {QStringLiteral("dev.xarbit.appgrid"), old, false},
                                                   {QStringLiteral("dev.xarbit.appgrid.launcher"), fresh, false}},
                                                  byPopup);
        QCOMPARE(byPopup.group(QStringLiteral("General")).readEntry("gridColumns", 0), 7);

        KConfig byLauncher(dir.filePath(QStringLiteral("bylauncher")), KConfig::SimpleConfig);
        AppletMigration::copySettingsToStandalone({{QStringLiteral("dev.xarbit.appgrid.launcher"), fresh, true},
                                                   {QStringLiteral("dev.xarbit.appgrid.panel"), popup, false},
                                                   {QStringLiteral("dev.xarbit.appgrid"), old, false}},
                                                  byLauncher);
        QCOMPARE(byLauncher.group(QStringLiteral("General")).readEntry("gridColumns", 0), 7);

        KConfig alone(dir.filePath(QStringLiteral("alone")), KConfig::SimpleConfig);
        AppletMigration::copySettingsToStandalone(
            {{QStringLiteral("dev.xarbit.appgrid.panel"), popup, true}, {QStringLiteral("dev.xarbit.appgrid.launcher"), fresh, false}},
            alone);
        QCOMPARE(alone.group(QStringLiteral("General")).readEntry("gridColumns", 0), 4);
    }

    // The bug the one-shot flag prevents: the user unhides everything, and a
    // later start must not hide the 1.9 list again.
    void anEmptiedListStaysEmpty()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        KConfig applet(dir.filePath(QStringLiteral("appletrc")), KConfig::SimpleConfig);
        KConfigGroup general = applet.group(QStringLiteral("General"));
        general.writeEntry("hiddenApps", QStringList{QStringLiteral("h.desktop")});
        KConfig appgridrc(dir.filePath(QStringLiteral("appgridrc")), KConfig::SimpleConfig);
        AppletMigration::copySettingsToStandalone({{QStringLiteral("dev.xarbit.appgrid.launcher"), general, true}}, appgridrc);
        appgridrc.group(QStringLiteral("General")).writeEntry("hiddenApps", QStringList());
        AppletMigration::copySettingsToStandalone({{QStringLiteral("dev.xarbit.appgrid.launcher"), general, true}}, appgridrc);
        QVERIFY(appgridrc.group(QStringLiteral("General")).readEntry("hiddenApps", QStringList()).isEmpty());
    }

    void ownerLaunchArgsCarryTheId()
    {
        QCOMPARE(StandaloneClient::ownerLaunchArgs(QStringLiteral("12"), {QStringLiteral("--configure")}),
                 QStringList({QStringLiteral("--configure"), QStringLiteral("--plasmoid-id=12")}));
        QCOMPARE(StandaloneClient::ownerLaunchArgs(QStringLiteral("12"), {}), QStringList{QStringLiteral("--plasmoid-id=12")});
    }
};

QTEST_GUILESS_MAIN(TestAppletMigration)

#include "test_appletmigration.moc"
