/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    A favourites reorder in the launcher reaches appgridrc: the controller's
    grouped model, launch state store and file, wired as the daemon wires
    them. Runs through run-with-activities.sh (private bus, throwaway home).
*/

#include "appfiltermodel.h"
#include "appgridconfig.h"
#include "appgridcontroller.h"
#include "appgridfavoritesmodel.h"
#include "configsync.h"
#include "favoritesgroupedmodel.h"
#include "launchstatestore.h"

#include <KConfig>
#include <KConfigGroup>
#include <QStandardPaths>
#include <QTest>

class TestControllerPersist : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase()
    {
        if (!qEnvironmentVariableIsSet("APPGRID_TEST_PRIVATE_BUS")) {
            QSKIP("talks to kactivitymanagerd: run through run-with-activities.sh");
        }
        // The layout the user had, as a 2.0 pre-release stored it: two folders
        // (JSON strings), then an app; and the launch counts still in appgridrc.
        KConfig rc(QStringLiteral("appgridrc"), KConfig::SimpleConfig);
        KConfigGroup general = rc.group(QStringLiteral("General"));
        general.writeEntry("favoriteFolders",
                           QStringList{QStringLiteral("{\"id\":\"f1\",\"members\":[\"c.desktop\"],\"name\":\"One\"}"),
                                       QStringLiteral("{\"id\":\"f2\",\"members\":[\"d.desktop\"],\"name\":\"Two\"}")});
        general.writeEntry("favoriteLayout", QStringList{QStringLiteral("folder:f1"), QStringLiteral("folder:f2"), QStringLiteral("app:a.desktop")});
        general.writeEntry("launchCounts", QStringList{QStringLiteral("a.desktop=4")});
        QVERIFY(ConfigSync::now(rc));
    }

    // The controller follows the launcher settings it is given: the Panel
    // widget's QML no longer pushes them, which built the controller at
    // login (review 2026-12-14, D2-DS).
    void followsItsConfig()
    {
        AppGridController controller;
        AppGridConfig config;
        config.setSearchShowsHidden(true);
        controller.setConfig(&config);
        QVERIFY(controller.appsModel()->searchShowsHidden());
        config.setSearchShowsHidden(false);
        QVERIFY(!controller.appsModel()->searchShowsHidden());
    }

    void reorderReachesTheFile()
    {
        AppGridController controller;
        FavoritesGroupedModel *grouped = controller.favoritesGroupedModel();
        grouped->setFavorites({QStringLiteral("a.desktop"), QStringLiteral("c.desktop"), QStringLiteral("d.desktop")});
        QCOMPARE(grouped->layout().tokens, (QStringList{QStringLiteral("folder:f1"), QStringLiteral("folder:f2"), QStringLiteral("app:a.desktop")}));
        // The app between the two folders.
        QVERIFY(grouped->moveEntry(2, 1));
        const QStringList moved{QStringLiteral("folder:f1"), QStringLiteral("app:a.desktop"), QStringLiteral("folder:f2")};
        QCOMPARE(grouped->layout().tokens, moved);
        QTest::qWait(1500);
        KConfig rc(QStringLiteral("appgridrc"), KConfig::SimpleConfig);
        QCOMPARE(rc.group(QStringLiteral("General")).readEntry("favoriteLayout", QStringList()), moved);
        // Migrated: each folder its own group, the JSON key gone; the launch
        // counts moved to the state file.
        QVERIFY(!rc.group(QStringLiteral("General")).hasKey("favoriteFolders"));
        QCOMPARE(rc.group(QStringLiteral("FavoriteFolders")).group(QStringLiteral("f2")).readEntry("Members", QStringList()),
                 QStringList{QStringLiteral("d.desktop")});
        QVERIFY(!rc.group(QStringLiteral("General")).hasKey("launchCounts"));
        KConfig state(QStringLiteral("appgridstaterc"), KConfig::SimpleConfig, QStandardPaths::GenericStateLocation);
        QCOMPARE(state.group(QStringLiteral("LaunchCounts")).readEntry("a.desktop", 0), 4);
    }

    // QA 2026-12-14, QA11: hiding an app reaches the folder view through the
    // controller, and unhiding brings it back.
    void hidingReachesTheGroupedViews()
    {
        AppGridController controller;
        FavoritesGroupedModel *grouped = controller.favoritesGroupedModel();
        grouped->setFavorites({QStringLiteral("a.desktop"), QStringLiteral("c.desktop"), QStringLiteral("d.desktop")});
        QCOMPARE(grouped->folderOfMember(QStringLiteral("c.desktop")), QStringLiteral("f1"));
        controller.launchState()->hide(QStringLiteral("c.desktop"));
        QCOMPARE(grouped->folderOfMember(QStringLiteral("c.desktop")), QString());
        controller.launchState()->unhide(QStringLiteral("c.desktop"));
        QCOMPARE(grouped->folderOfMember(QStringLiteral("c.desktop")), QStringLiteral("f1"));
    }

    // QA 2026-12-14, QA1: unfavouriting through the favourites model - from
    // any caller, the drag preview's too - takes the app out of its folder.
    // Before, only the QML manager did, and a folder kept a member that was
    // no favourite: hidden, yet "in" the folder for the menus.
    void unfavouritingLeavesNoFolderMember()
    {
        AppGridController controller;
        FavoritesGroupedModel *grouped = controller.favoritesGroupedModel();
        QTRY_VERIFY(controller.favoritesModel()->enabled());
        const auto membersOfF1 = [grouped]() {
            const auto &folders = grouped->layout().folders;
            for (const auto &f : folders) {
                if (f.id == QLatin1String("f1")) {
                    return f.members;
                }
            }
            return QStringList{QStringLiteral("<no f1>")};
        };
        QCOMPARE(membersOfF1(), QStringList{QStringLiteral("c.desktop")});
        controller.favoritesModel()->removeFavorite(QStringLiteral("applications:c.desktop"));
        QCOMPARE(membersOfF1(), QStringList());
    }
};

QTEST_MAIN(TestControllerPersist)
#include "test_controllerpersist.moc"
