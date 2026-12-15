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
#include "menutreemodel.h"

#include <KConfig>
#include <KConfigGroup>
#include <KService>
#include <KSycoca>
#include <QDir>
#include <QFile>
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

    // The settings' category list is the menu's, and follows the installed
    // apps: a menu group a new app fills is in it (the KDE menu's categories
    // are the only ones, owner's decision 2026-12-15).
    void theCategoryListFollowsAnInstall()
    {
        const QString menus = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + QStringLiteral("/menus");
        const QString applications = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + QStringLiteral("/applications");
        QVERIFY(QDir().mkpath(menus));
        QVERIFY(QDir().mkpath(applications));
        const auto writeMenu = [&menus](const QByteArray &groups) {
            for (const char *name : {"applications.menu", "plasma-applications.menu"}) {
                QFile menu(menus + QLatin1Char('/') + QLatin1String(name));
                QVERIFY(menu.open(QIODevice::WriteOnly | QIODevice::Truncate));
                menu.write(
                    "<!DOCTYPE Menu PUBLIC \"-//freedesktop//DTD Menu 1.0//EN\" \"http://www.freedesktop.org/standards/menu-spec/1.0/menu.dtd\">\n"
                    "<Menu><Name>Applications</Name><DefaultAppDirs/><DefaultDirectoryDirs/>"
                    + groups + "</Menu>\n");
            }
        };
        const auto install = [&applications](const char *id, const char *category) {
            QFile app(applications + QLatin1Char('/') + QLatin1String(id));
            QVERIFY(app.open(QIODevice::WriteOnly | QIODevice::Truncate));
            app.write(QByteArray("[Desktop Entry]\nType=Application\nName=") + id + "\nExec=true\nCategories=" + category + ";\n");
        };
        // Two groups; the second is empty, so not shown, until an app for it
        // is installed.
        writeMenu(
            "<Menu><Name>AppGridTestOne</Name><Include><Category>X-AppGridTestOne</Category></Include></Menu>"
            "<Menu><Name>AppGridTestTwo</Name><Include><Category>X-AppGridTestTwo</Category></Include></Menu>");
        install("appgrid-test-one.desktop", "X-AppGridTestOne");
        KSycoca::self()->ensureCacheValid();

        AppGridController controller;
        const auto names = [&controller] {
            QStringList out;
            for (const QVariant &entry : controller.categoryList()) {
                out.append(entry.toMap().value(QStringLiteral("name")).toString());
            }
            return out;
        };
        QTRY_VERIFY(names().contains(QStringLiteral("AppGridTestOne")));
        QVERIFY(!names().contains(QStringLiteral("AppGridTestTwo")));

        QTest::qSleep(1100); // KSycoca compares directory times to the second
        install("appgrid-test-two.desktop", "X-AppGridTestTwo");
        // Until KSycoca has rebuilt: its databaseChanged reloads the model.
        QTRY_VERIFY((KSycoca::self()->ensureCacheValid(), KService::serviceByStorageId(QStringLiteral("appgrid-test-two.desktop"))));
        QTRY_VERIFY2(names().contains(QStringLiteral("AppGridTestTwo")), qPrintable(names().join(u',')));

        // The folder tree is built with the apps, read or not, and follows
        // the install too: both groups are folders at its top.
        MenuTreeModel *tree = controller.menuTreeModel();
        QStringList folders;
        for (int row = 0; row < tree->rowCount(); ++row) {
            folders << tree->data(tree->index(row), Qt::DisplayRole).toString();
        }
        QVERIFY2(folders.contains(QStringLiteral("AppGridTestOne")) && folders.contains(QStringLiteral("AppGridTestTwo")), qPrintable(folders.join(u',')));

        QFile::remove(applications + QStringLiteral("/appgrid-test-one.desktop"));
        QFile::remove(applications + QStringLiteral("/appgrid-test-two.desktop"));
        writeMenu("<Include><All/></Include>");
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
