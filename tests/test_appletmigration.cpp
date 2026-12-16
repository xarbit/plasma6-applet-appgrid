/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    AppletMigration: a 1.9 applet's settings and launch lists move to the
    shared files once and only once, each list only where it is missing.
    Also the flags a plasmoid starts the daemon with on its own behalf.
*/

#include "appletmigration.h"
#include "standaloneclient.h"

#include <KConfig>
#include <KConfigGroup>

#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QTest>

#include <unistd.h>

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
        KConfig state(dir.filePath(QStringLiteral("appgridstaterc")), KConfig::SimpleConfig);
        AppletMigration::copySettingsToStandalone(general, appgridrc, state);
        QCOMPARE(appgridrc.group(QStringLiteral("General")).readEntry("gridColumns", 0), 7);

        // A later change in the applet no longer reaches the daemon.
        general.writeEntry("gridColumns", 3);
        AppletMigration::copySettingsToStandalone(general, appgridrc, state);
        QCOMPARE(appgridrc.group(QStringLiteral("General")).readEntry("gridColumns", 0), 7);
    }

    // The daemon ran first and the user set something there: the applet's
    // hand-over fills only what is not set (review 2026-12-13, C9-DS). A list
    // holding a comma comes over as the same list (C10-DS).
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
        KConfig state(dir.filePath(QStringLiteral("appgridstaterc")), KConfig::SimpleConfig);
        AppletMigration::copySettingsToStandalone(general, appgridrc, state);

        KConfig reread(dir.filePath(QStringLiteral("appgridrc")), KConfig::SimpleConfig);
        QCOMPARE(reread.group(QStringLiteral("General")).readEntry("gridColumns", 0), 9);
        // The panel button stays in the widget's config (C4-GLM).
        QVERIFY(!reread.group(QStringLiteral("General")).hasKey("menuLabel"));
        QCOMPARE(reread.group(QStringLiteral("General")).readEntry("headerActions", QStringList()), actions);
    }

    // 1.9 kept the launch lists in the applet: the hidden apps go to appgridrc,
    // the recents and counts to the state file. The daemon may have run first
    // and recorded a launch or a hide: the 1.9 lists join it, nothing of
    // either goes - its hidden apps came back and its recents went (review
    // 2026-12-15, C1-OP, C2-SO).
    void launchStateGoesWhereItLivesNow()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        KConfig applet(dir.filePath(QStringLiteral("appletrc")), KConfig::SimpleConfig);
        KConfigGroup general = applet.group(QStringLiteral("General"));
        general.writeEntry("hiddenApps", QStringList{QStringLiteral("h.desktop")});
        general.writeEntry("recentApps", QStringList{QStringLiteral("old.desktop")});
        general.writeEntry("launchCounts", QStringList{QStringLiteral("old.desktop=9")});

        KConfig appgridrc(dir.filePath(QStringLiteral("appgridrc")), KConfig::SimpleConfig);
        KConfig state(dir.filePath(QStringLiteral("appgridstaterc")), KConfig::SimpleConfig);
        // The daemon ran first and recorded a launch, and the user hid an app.
        state.group(QStringLiteral("General")).writeEntry("recentApps", QStringList{QStringLiteral("new.desktop")});
        appgridrc.group(QStringLiteral("General")).writeEntry("hiddenApps", QStringList{QStringLiteral("newly-hidden.desktop")});

        AppletMigration::copySettingsToStandalone(general, appgridrc, state);
        const KConfigGroup config = appgridrc.group(QStringLiteral("General"));
        const KConfigGroup stateGeneral = state.group(QStringLiteral("General"));
        QCOMPARE(config.readEntry("hiddenApps", QStringList()), (QStringList{QStringLiteral("newly-hidden.desktop"), QStringLiteral("h.desktop")}));
        QVERIFY(!config.hasKey("recentApps"));
        QVERIFY(!config.hasKey("launchCounts"));
        QCOMPARE(stateGeneral.readEntry("recentApps", QStringList()), (QStringList{QStringLiteral("new.desktop"), QStringLiteral("old.desktop")}));
        QVERIFY(!stateGeneral.hasKey("launchCounts"));
        QCOMPARE(state.group(QStringLiteral("LaunchCounts")).readEntry("old.desktop", 0), 9);
    }

    // 1.9 kept the launch state per widget: a user of both variants keeps
    // both widgets' hidden apps and recents, and the launches of both count
    // (review 2026-12-14, C2-GLM). The settings are the first widget's.
    void everyWidgetsLaunchStateComesAlong()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        KConfig applets(dir.filePath(QStringLiteral("appletsrc")), KConfig::SimpleConfig);
        KConfigGroup center = applets.group(QStringLiteral("Center"));
        center.writeEntry("hiddenApps", QStringList{QStringLiteral("a.desktop")});
        center.writeEntry("recentApps", QStringList{QStringLiteral("r1.desktop")});
        center.writeEntry("launchCounts", QStringList{QStringLiteral("x.desktop=2")});
        center.writeEntry("gridColumns", 6);
        KConfigGroup panel = applets.group(QStringLiteral("Panel"));
        panel.writeEntry("hiddenApps", QStringList{QStringLiteral("b.desktop")});
        panel.writeEntry("recentApps", QStringList{QStringLiteral("r2.desktop"), QStringLiteral("r1.desktop")});
        panel.writeEntry("launchCounts", QStringList{QStringLiteral("x.desktop=3"), QStringLiteral("y.desktop=1")});
        panel.writeEntry("gridColumns", 9);

        KConfig appgridrc(dir.filePath(QStringLiteral("appgridrc")), KConfig::SimpleConfig);
        KConfig state(dir.filePath(QStringLiteral("appgridstaterc")), KConfig::SimpleConfig);
        AppletMigration::copySettingsToStandalone(center, appgridrc, state, {panel});
        const KConfigGroup config = appgridrc.group(QStringLiteral("General"));
        QCOMPARE(config.readEntry("hiddenApps", QStringList()), (QStringList{QStringLiteral("a.desktop"), QStringLiteral("b.desktop")}));
        QCOMPARE(config.readEntry("gridColumns", 0), 6);
        QCOMPARE(state.group(QStringLiteral("General")).readEntry("recentApps", QStringList()),
                 (QStringList{QStringLiteral("r1.desktop"), QStringLiteral("r2.desktop")}));
        const KConfigGroup counts = state.group(QStringLiteral("LaunchCounts"));
        QCOMPARE(counts.readEntry("x.desktop", 0), 5);
        QCOMPARE(counts.readEntry("y.desktop", 0), 1);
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
        KConfig state(dir.filePath(QStringLiteral("appgridstaterc")), KConfig::SimpleConfig);
        AppletMigration::copySettingsToStandalone(general, appgridrc, state);
        appgridrc.group(QStringLiteral("General")).writeEntry("hiddenApps", QStringList());
        AppletMigration::copySettingsToStandalone(general, appgridrc, state);
        QVERIFY(appgridrc.group(QStringLiteral("General")).readEntry("hiddenApps", QStringList()).isEmpty());
    }

    // The marker that makes the counts' sum one-shot is in appgridrc: when
    // that cannot be written (a read-only or full ~/.config) and the counts
    // could, every plasmashell start added the 1.9 counts again (review
    // 2026-12-15, C8-OP). Nothing is counted until the marker is saved.
    void anUnsavedMarkerAddsNoCounts()
    {
        if (::geteuid() == 0) {
            QSKIP("root writes into a read-only directory");
        }
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString locked = dir.filePath(QStringLiteral("locked"));
        QVERIFY(QDir().mkpath(locked));
        KConfig applet(dir.filePath(QStringLiteral("appletrc")), KConfig::SimpleConfig);
        KConfigGroup general = applet.group(QStringLiteral("General"));
        general.writeEntry("launchCounts", QStringList{QStringLiteral("old.desktop=9")});
        KConfig appgridrc(locked + QStringLiteral("/appgridrc"), KConfig::SimpleConfig);
        const QString statePath = dir.filePath(QStringLiteral("appgridstaterc"));
        KConfig state(statePath, KConfig::SimpleConfig);
        QVERIFY(QFile::setPermissions(locked, QFileDevice::ReadOwner | QFileDevice::ExeOwner));
        AppletMigration::copySettingsToStandalone(general, appgridrc, state);
        QVERIFY(QFile::setPermissions(locked, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner));
        const KConfig reread(statePath, KConfig::SimpleConfig);
        QVERIFY(!reread.group(QStringLiteral("LaunchCounts")).hasKey("old.desktop"));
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
