/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    A favourites reorder in the launcher reaches appgridrc: the controller's
    grouped model, launch state store and file, wired as the daemon wires
    them. Runs through run-with-activities.sh (private bus, throwaway home).
*/

#include "appgridconfig.h"
#include "apps/appfiltermodel.h"
#include "common/appgridfiles.h"
#include "core/appgridcontroller.h"
#include "core/appgridcore.h"
#include "favorites/appgridfavoritesmodel.h"
#include "favorites/favoritesgroupedmodel.h"
#include "favorites/favoritesstore.h"
#include "menu/menutreemodel.h"
#include "state/configsync.h"
#include "state/launchstatestore.h"
#include "usage/newappstracker.h"

#include <KConfig>
#include <KConfigGroup>
#include <KService>
#include <KSharedConfig>
#include <KSycoca>
#include <QDir>
#include <QFile>
#include <QPointer>
#include <QScopeGuard>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTest>
#include <QUrl>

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

    // The favourites switched off (General - Features): the search ranks
    // none and lists no favourite outside the menu; on again, they are back
    // - kept, not removed.
    void noFavoritesInTheSearchWhenSwitchedOff()
    {
        // An installed app: a dead favourite is never listed.
        const QString applications = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + QStringLiteral("/applications");
        QVERIFY(QDir().mkpath(applications));
        QFile app(applications + QStringLiteral("/appgrid-off-test.desktop"));
        QVERIFY(app.open(QIODevice::WriteOnly | QIODevice::Truncate));
        app.write("[Desktop Entry]\nType=Application\nName=Off Test\nExec=true\n");
        app.close();
        KSycoca::self()->ensureCacheValid();
        QTRY_VERIFY(KService::serviceByStorageId(QStringLiteral("appgrid-off-test.desktop")));
        AppGridController controller;
        AppGridConfig config;
        controller.setConfig(&config);
        QTRY_VERIFY(controller.favoritesModel()->enabled());
        const QString id = QStringLiteral("appgrid-off-test.desktop");
        controller.favoritesGroupedModel()->addFavorites({id});
        // Gone again however the test ends: the next ones count favourites.
        const auto removeIt = qScopeGuard([&controller, &config, &id]() {
            config.setEnableFavorites(true);
            QTRY_VERIFY(controller.favoritesModel() && controller.favoritesModel()->enabled());
            controller.favoritesGroupedModel()->removeFavorite(id);
        });
        QTRY_VERIFY(controller.appsModel()->favoriteApps().contains(id));
        const QPointer<AppGridFavoritesModel> before = controller.favoritesModel();
        QSignalSpy changed(&controller, &AppGridController::favoritesChanged);
        config.setEnableFavorites(false);
        QCOMPARE(changed.count(), 1);
        QVERIFY(controller.appsModel()->favoriteApps().isEmpty());
        // Not there at all: no models, and the process's let go - no
        // KActivities client runs for them.
        QCOMPARE(controller.favoritesModel(), nullptr);
        QCOMPARE(controller.favoritesGroupedModel(), nullptr);
        QVERIFY(before.isNull());
        config.setEnableFavorites(true);
        QCOMPARE(changed.count(), 2);
        // Kept, read again.
        QTRY_VERIFY(controller.appsModel()->favoriteApps().contains(id));
    }

    // A view with the favourites, their last holder, closed right after an
    // edit: it goes cleanly, and the edit is kept (review of 2026-12-20). A
    // smoke test: whether the feature's model resets while it goes, which
    // ~ControllerFavorites guards against, is KActivities' to decide.
    void aViewGoesRightAfterAnEdit()
    {
        QString id;
        {
            AppGridController controller;
            AppGridConfig config;
            controller.setConfig(&config);
            QTRY_VERIFY(controller.favoritesModel()->enabled());
            id = controller.favoritesGroupedModel()->createEmptyFolder(QStringLiteral("Gone with it"));
            QVERIFY(!id.isEmpty());
        }
        AppGridController again;
        AppGridConfig config;
        again.setConfig(&config);
        // Gone again however the test ends: the next ones count folders.
        const auto ungroupIt = qScopeGuard([&again, &id]() {
            again.favoritesGroupedModel()->ungroupFolder(id);
        });
        QTRY_VERIFY(again.favoritesModel()->enabled());
        QVERIFY2(again.favoritesGroupedModel()->indexOfFolder(id) >= 0, "the edit was kept");
    }

    // The usage history switched off (General - Features): no history for
    // the views, and the process reads it only while a view holds it. The
    // views share the settings but follow a change one after the other:
    // the history stays until the last lets go.
    void theUsageHistoryGoesWithTheLastViewThatHasIt()
    {
        AppGridController one;
        AppGridConfig oneConfig;
        one.setConfig(&oneConfig);
        AppGridController two;
        AppGridConfig twoConfig;
        twoConfig.setEnableUsageHistory(false);
        two.setConfig(&twoConfig);
        QVERIFY(one.appUsage());
        QCOMPARE(two.appUsage(), nullptr);
        QSignalSpy changed(&one, &AppGridController::appUsageChanged);
        const std::weak_ptr<AppUsageProvider> held = AppGridCore::shared()->usageHistory();
        QVERIFY(!held.expired());
        oneConfig.setEnableUsageHistory(false);
        QCOMPARE(changed.count(), 1);
        QCOMPARE(one.appUsage(), nullptr);
        QVERIFY2(held.expired(), "no view holds it: its queries stop");
        twoConfig.setEnableUsageHistory(true);
        QVERIFY(two.appUsage());
        // The other view's history is not this one's: no scores rank its
        // search, nor sort it (review of 2026-12-20).
        AppGridCore::shared()->usageHistory()->setScores({{QStringLiteral("scored.desktop"), 5}});
        QCOMPARE(two.appsModel()->frecencyScores().value(QStringLiteral("scored.desktop")), 5);
        QVERIFY(one.appsModel()->frecencyScores().isEmpty());
        QCOMPARE(one.launchService()->reportsUse(), false);
        QCOMPARE(two.launchService()->reportsUse(), true);
        // Without settings, nothing is reported.
        AppGridController none;
        QCOMPARE(none.launchService()->reportsUse(), false);
    }

    // The new-app badge switched off (General - Enable/Disable Core
    // Features): no new apps for the view, and the tracker runs only while
    // a view holds it. The last switched off forgets what it saw; a view
    // merely closed does not.
    void theNewAppBadgeGoesWithTheLastViewThatHasIt()
    {
        AppGridController one;
        AppGridConfig oneConfig;
        one.setConfig(&oneConfig);
        AppGridController two;
        AppGridConfig twoConfig;
        two.setConfig(&twoConfig);
        const std::weak_ptr<NewAppsTracker> held = AppGridCore::shared()->newApps();
        QVERIFY(!held.expired());
        // The apps load on their own: the first pass with them seeds. A
        // machine with none installed has nothing to see.
        const bool appsThere = QTest::qWaitFor([]() {
            return !AppGridCore::shared()->appModel()->storageIds().isEmpty();
        });
        if (!appsThere) {
            QSKIP("no apps installed: nothing for the tracker to see");
        }
        const KSharedConfig::Ptr state = KSharedConfig::openStateConfig(AppGridFiles::state());
        QTRY_VERIFY2((state->reparseConfiguration(), state->hasGroup(QStringLiteral("NewApps"))), "the first pass seeded what it saw");
        // Off in one view while the other shows it: kept, and still run.
        oneConfig.setShowNewAppBadge(false);
        QVERIFY(!held.expired());
        state->reparseConfiguration();
        QVERIFY2(state->hasGroup(QStringLiteral("NewApps")), "the other view still shows it: not forgotten");
        twoConfig.setShowNewAppBadge(false);
        QVERIFY2(held.expired(), "no view holds it");
        state->reparseConfiguration();
        QVERIFY2(!state->hasGroup(QStringLiteral("NewApps")), "forgotten: on again it starts fresh");
        {
            AppGridController shown;
            AppGridConfig shownConfig;
            shown.setConfig(&shownConfig);
        }
        state->reparseConfiguration();
        QVERIFY2(state->hasGroup(QStringLiteral("NewApps")), "closed, not switched off: kept");
        // Without settings (no switch either): let go, nothing forgotten.
        {
            AppGridController bare;
            AppGridConfig bareConfig;
            bare.setConfig(&bareConfig);
            bare.setConfig(nullptr);
        }
        state->reparseConfiguration();
        QVERIFY2(state->hasGroup(QStringLiteral("NewApps")), "no settings, not switched off: kept");
    }

    // The badge on, the usage history off: AppGrid tells KActivities
    // nothing, yet an app opened from it is no longer new (review
    // 2026-12-20, S1) - and stays so.
    void anAppOpenedIsNoLongerNewWithoutTheHistory()
    {
        const QString applications = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + QStringLiteral("/applications");
        QVERIFY(QDir().mkpath(applications));
        AppGridController controller;
        AppGridConfig config;
        config.setEnableUsageHistory(false);
        controller.setConfig(&config);
        QVERIFY(!controller.launchService()->reportsUse());
        if (!QTest::qWaitFor([]() {
                return !AppGridCore::shared()->appModel()->storageIds().isEmpty();
            })) {
            QSKIP("no apps installed: no baseline to be new against");
        }
        const QString id = QStringLiteral("appgrid-newly-installed.desktop");
        QFile app(applications + QLatin1Char('/') + id);
        const auto removeIt = qScopeGuard([&app]() {
            QFile::remove(app.fileName());
        });
        QVERIFY(app.open(QIODevice::WriteOnly | QIODevice::Truncate));
        app.write("[Desktop Entry]\nType=Application\nName=Newly Installed\nExec=true\nCategories=Utility;\n");
        app.close();
        KSycoca::self()->ensureCacheValid();
        // As the launcher does on open: the apps read again.
        QTRY_VERIFY_WITH_TIMEOUT((controller.refreshApps(), controller.appsModel()->isNewApp(id)), 10000);
        // A view that let the badge go no longer tells it what it opens,
        // while another still shows it (review of R2).
        {
            AppGridController other;
            AppGridConfig otherConfig;
            otherConfig.setEnableUsageHistory(false);
            other.setConfig(&otherConfig);
            otherConfig.setShowNewAppBadge(false);
            Q_EMIT other.launchService()->appLaunched(id);
            QVERIFY2(controller.appsModel()->isNewApp(id), "not this view's to say");
        }
        Q_EMIT controller.launchService()->appLaunched(id);
        QVERIFY(!controller.appsModel()->isNewApp(id));
        AppGridCore::shared()->newApps()->refresh(AppGridCore::shared()->appModel()->storageIds());
        QVERIFY2(!controller.appsModel()->isNewApp(id), "not new again on the next pass");
    }

    // The activity setting reaches the history: one made after it is
    // scoped from the start, one held follows a change (review of R1).
    void theHistoryFollowsTheActivitySetting()
    {
        AppGridController controller;
        AppGridConfig config;
        config.setEnableActivities(true);
        controller.setConfig(&config);
        const std::shared_ptr<AppUsageProvider> history = AppGridCore::shared()->usageHistory();
        QVERIFY(history->isActivityScoped());
        config.setEnableActivities(false);
        QVERIFY(!history->isActivityScoped());
    }

    // Two views in one process (two Panel widgets) follow a change one
    // after the other: the favourites stay while one still has them, and
    // go with the last.
    void theFavoritesGoWithTheLastViewThatHasThem()
    {
        AppGridController one;
        AppGridConfig oneConfig;
        one.setConfig(&oneConfig);
        AppGridController two;
        AppGridConfig twoConfig;
        twoConfig.setEnableFavorites(false);
        two.setConfig(&twoConfig);
        QCOMPARE(two.favoritesModel(), nullptr);
        const QPointer<AppGridFavoritesModel> shared = one.favoritesModel();
        QVERIFY(shared);
        twoConfig.setEnableFavorites(true);
        QCOMPARE(two.favoritesModel(), shared.data());
        QVERIFY(two.favoritesGroupedModel() != one.favoritesGroupedModel());
        oneConfig.setEnableFavorites(false);
        QVERIFY2(shared, "the other view still has them");
        twoConfig.setEnableFavorites(false);
        QVERIFY2(shared.isNull(), "gone with the last");
    }

    // The category the launcher opens on follows its group moved in AppGrid
    // (review 2026-12-20, K5): moved into Utilities, it opens there.
    void theStartCategoryFollowsAMove()
    {
        AppGridController controller;
        AppGridConfig config;
        config.setStartCategory(QStringLiteral("Games"));
        controller.setConfig(&config);
        Q_EMIT controller.menuTreeModel()->groupMoved(QStringLiteral("Office/"), QStringLiteral("Utilities/Office/"));
        QCOMPARE(config.startCategory(), QStringLiteral("Games"));
        Q_EMIT controller.menuTreeModel()->groupMoved(QStringLiteral("Games/"), QStringLiteral("Utilities/Games/"));
        QCOMPARE(config.startCategory(), QStringLiteral("Utilities"));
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
        // Until KSycoca has the menu and the app: the controller reads them as
        // they are then. (Its KRunner results, made with it until they became
        // lazy, had KSycoca check by the way, and this test leaned on it.)
        QTRY_VERIFY((KSycoca::self()->ensureCacheValid(), KService::serviceByStorageId(QStringLiteral("appgrid-test-one.desktop"))));

        AppGridController controller;
        AppGridConfig config; // the favourites on, as by default
        controller.setConfig(&config);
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
        AppGridConfig config; // the favourites on, as by default
        controller.setConfig(&config);
        FavoritesGroupedModel *grouped = controller.favoritesGroupedModel();
        grouped->store()->setMembers({QStringLiteral("a.desktop"), QStringLiteral("c.desktop"), QStringLiteral("d.desktop")});
        QCOMPARE(grouped->layout().tokens, (QStringList{QStringLiteral("folder:f1"), QStringLiteral("folder:f2"), QStringLiteral("app:a.desktop")}));
        // The app between the two folders.
        QVERIFY(grouped->moveEntry(2, 1));
        const QStringList moved{QStringLiteral("folder:f1"), QStringLiteral("app:a.desktop"), QStringLiteral("folder:f2")};
        QCOMPARE(grouped->layout().tokens, moved);
        QTest::qWait(1500);
        KConfig rc(QStringLiteral("appgridrc"), KConfig::SimpleConfig);
        QCOMPARE(rc.group(QStringLiteral("General")).readEntry("favoriteLayout", QStringList()), moved);
        // Migrated: each folder its own group, the JSON key gone; the launch
        // counts gone, not moved - KActivities is the record (#242).
        QVERIFY(!rc.group(QStringLiteral("General")).hasKey("favoriteFolders"));
        QCOMPARE(rc.group(QStringLiteral("FavoriteFolders")).group(QStringLiteral("f2")).readEntry("Members", QStringList()),
                 QStringList{QStringLiteral("d.desktop")});
        QVERIFY(!rc.group(QStringLiteral("General")).hasKey("launchCounts"));
        KConfig state(QStringLiteral("appgridstaterc"), KConfig::SimpleConfig, QStandardPaths::GenericStateLocation);
        QVERIFY(!state.hasGroup(QStringLiteral("LaunchCounts")));
    }

    // QA 2026-12-14, QA11: hiding an app reaches the folder view through the
    // controller, and unhiding brings it back.
    void hidingReachesTheGroupedViews()
    {
        AppGridController controller;
        AppGridConfig config; // the favourites on, as by default
        controller.setConfig(&config);
        FavoritesGroupedModel *grouped = controller.favoritesGroupedModel();
        grouped->store()->setMembers({QStringLiteral("a.desktop"), QStringLiteral("c.desktop"), QStringLiteral("d.desktop")});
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
        AppGridConfig config; // the favourites on, as by default
        controller.setConfig(&config);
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
        // Unfavourited in AppGrid (through its store): the place goes too.
        grouped->removeFavorite(QStringLiteral("applications:c.desktop"));
        QCOMPARE(membersOfF1(), QStringList());
    }

    // #243: a document dropped from Dolphin, as "file:///…", into a folder:
    // stored in the one spelling KActivities has, it stays in its folder
    // when the launcher reloads; unfavourited, it leaves the folder and the
    // file, and a reload does not bring it back. The folder stays.
    void aDroppedDocumentStaysInItsFolderUntilUnfavourited()
    {
        const QString path = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + QStringLiteral("/appgrid-test-note.txt");
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("note");
        file.close();
        const QString url = QUrl::fromLocalFile(path).toString();
        const auto membersOf = [](const FavoritesGroupedModel *grouped, const QString &id) {
            for (const auto &f : grouped->layout().folders) {
                if (f.id == id) {
                    return f.members;
                }
            }
            return QStringList{QStringLiteral("<no folder>")};
        };
        const auto storedMembersOfF2 = [] {
            KConfig rc(QStringLiteral("appgridrc"), KConfig::SimpleConfig);
            return rc.group(QStringLiteral("FavoriteFolders")).group(QStringLiteral("f2")).readEntry("Members", QStringList());
        };
        {
            AppGridController controller;
            AppGridConfig config; // the favourites on, as by default
            controller.setConfig(&config);
            FavoritesGroupedModel *grouped = controller.favoritesGroupedModel();
            QTRY_VERIFY(controller.favoritesModel()->enabled());
            controller.favoritesModel()->addFavorite(url);
            grouped->addToFolder(QStringLiteral("f2"), url);
            QTRY_VERIFY2(controller.favoritesModel()->isFavorite(url), "KActivities lists it");
            QCOMPARE(grouped->folderOfMember(url), QStringLiteral("f2"));
            QVERIFY(membersOf(grouped, QStringLiteral("f2")).contains(path));
            QTRY_VERIFY(storedMembersOfF2().contains(path));
            QVERIFY(!storedMembersOfF2().contains(url));
        }
        {
            AppGridController controller;
            AppGridConfig config; // the favourites on, as by default
            controller.setConfig(&config);
            FavoritesGroupedModel *grouped = controller.favoritesGroupedModel();
            QTRY_VERIFY(controller.favoritesModel()->enabled());
            QTRY_COMPARE(grouped->folderOfMember(path), QStringLiteral("f2"));
            QVERIFY2(grouped->indexOfApp(url) < 0, "in its folder, not at the top level");
            grouped->removeFavorite(url);
            QVERIFY(!membersOf(grouped, QStringLiteral("f2")).contains(path));
            QTRY_VERIFY(!storedMembersOfF2().contains(path));
            QVERIFY2(membersOf(grouped, QStringLiteral("f2")) != QStringList{QStringLiteral("<no folder>")}, "the folder stays");
        }
        {
            AppGridController controller;
            AppGridConfig config; // the favourites on, as by default
            controller.setConfig(&config);
            FavoritesGroupedModel *grouped = controller.favoritesGroupedModel();
            QTRY_VERIFY(controller.favoritesModel()->enabled());
            QTest::qWait(500);
            QCOMPARE(grouped->folderOfMember(path), QString());
            QVERIFY(!controller.favoritesModel()->isFavorite(url));
        }
        QFile::remove(path);
    }

    // #243: a file favourite trashed in Dolphin left the favourites only
    // when something read it again - which nothing did. Rechecked (the
    // launcher does it on every open), it leaves; its folder keeps its
    // place, and the file restored brings it back there.
    void aTrashedFileLeavesOnRecheckAndComesBack()
    {
        const QString path = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + QStringLiteral("/appgrid-test-trashed.txt");
        const auto write = [&path] {
            QFile file(path);
            return file.open(QIODevice::WriteOnly) && file.write("x") == 1;
        };
        QVERIFY(write());
        AppGridController controller;
        AppGridConfig config; // the favourites on, as by default
        controller.setConfig(&config);
        AppGridFavoritesModel *favorites = controller.favoritesModel();
        FavoritesGroupedModel *grouped = controller.favoritesGroupedModel();
        QTRY_VERIFY(favorites->enabled());
        favorites->addFavorite(path);
        grouped->addToFolder(QStringLiteral("f1"), path);
        QTRY_VERIFY(favorites->isFavorite(path));
        QVERIFY(QFile::remove(path));
        favorites->recheckFiles();
        QTRY_VERIFY2(!favorites->isFavorite(path), "gone with its file");
        QCOMPARE(grouped->folderOfMember(path), QString());
        bool kept = false;
        for (const auto &f : grouped->layout().folders) {
            kept = kept || (f.id == QLatin1String("f1") && f.members.contains(path));
        }
        QVERIFY2(kept, "its place in the folder kept");
        QVERIFY(write());
        favorites->recheckFiles();
        QTRY_VERIFY2(favorites->isFavorite(path), "back with its file");
        QCOMPARE(grouped->folderOfMember(path), QStringLiteral("f1"));
        favorites->removeFavorite(path);
        QFile::remove(path);
    }

    // The owner's decision 3 (2026-12-18, #243) end to end: an add through
    // the store - here only "add to folder", no other call - is linked by
    // the store, shown at once, and stored in appgridrc only once
    // KActivities lists it.
    void anAddIsStoredOnlyOnceKActivitiesListsIt()
    {
        const QString path = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + QStringLiteral("/appgrid-test-confirmed.txt");
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("x");
        file.close();
        const auto storedMembersOfF1 = [] {
            KConfig rc(QStringLiteral("appgridrc"), KConfig::SimpleConfig);
            return rc.group(QStringLiteral("FavoriteFolders")).group(QStringLiteral("f1")).readEntry("Members", QStringList());
        };
        AppGridController controller;
        AppGridConfig config; // the favourites on, as by default
        controller.setConfig(&config);
        FavoritesGroupedModel *grouped = controller.favoritesGroupedModel();
        QTRY_VERIFY(controller.favoritesModel()->enabled());
        QVERIFY(!controller.favoritesModel()->isFavorite(path));
        grouped->addToFolder(QStringLiteral("f1"), QUrl::fromLocalFile(path).toString());
        QCOMPARE(grouped->folderOfMember(path), QStringLiteral("f1"));
        QVERIFY2(!grouped->layout().folders.isEmpty(), "a layout");
        bool storedNow = false;
        for (const auto &f : grouped->layout().folders) {
            storedNow = storedNow || f.members.contains(path);
        }
        QVERIFY2(!storedNow, "not stored before KActivities lists it");
        QVERIFY(!storedMembersOfF1().contains(path));
        QTRY_VERIFY2(controller.favoritesModel()->isFavorite(path), "the store linked it");
        QTRY_VERIFY2(storedMembersOfF1().contains(path), "stored once listed");
        controller.favoritesModel()->removeFavorite(path);
        QFile::remove(path);
    }

    // AppGrid keeps its own KActivities order, as Kickoff and Kicker keep
    // theirs (#243): a reorder here is that order too.
    void aReorderIsAppGridsKActivitiesOrder()
    {
        AppGridController controller;
        AppGridConfig config; // the favourites on, as by default
        controller.setConfig(&config);
        FavoritesGroupedModel *grouped = controller.favoritesGroupedModel();
        AppGridFavoritesModel *favorites = controller.favoritesModel();
        QTRY_VERIFY(favorites->enabled());
        const QStringList before = favorites->favoriteIds();
        for (const QString &id : before) {
            grouped->removeFavorite(id);
        }
        QTRY_VERIFY(favorites->favoriteIds().isEmpty());
        // Two files of the throwaway home: no app this machine may lack (an
        // app not installed is not shown - CI has neither Dolphin nor
        // Konsole).
        QStringList files;
        for (const char *name : {"order-one.txt", "order-two.txt"}) {
            files.append(QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + QLatin1Char('/') + QLatin1String(name));
            QFile file(files.last());
            QVERIFY(file.open(QIODevice::WriteOnly));
            file.write("x");
        }
        grouped->addFavorites(files);
        QTRY_COMPARE(favorites->favoriteIds().size(), 2);
        const QStringList listed = favorites->favoriteIds();
        // Folders of earlier tests stay (until dissolved): find the apps.
        QTRY_VERIFY(grouped->indexOfApp(listed.at(0)) >= 0 && grouped->indexOfApp(listed.at(1)) >= 0);
        QVERIFY(grouped->moveEntry(grouped->indexOfApp(listed.at(1)), grouped->indexOfApp(listed.at(0))));
        const QStringList reversed{listed.at(1), listed.at(0)};
        QTRY_COMPARE(favorites->favoriteIds(), reversed);
        for (const QString &id : reversed) {
            grouped->removeFavorite(id);
        }
        QTRY_VERIFY(favorites->favoriteIds().isEmpty());
    }

    // Another launcher process makes a folder; before this one has even
    // noticed (no event loop between), it makes one too. Both write the
    // top level's order: made on what is stored, both folders are in it
    // (#243) - made on its older copy, the other's was lost.
    void anEditHereKeepsAnotherProcesssEdit()
    {
        AppGridController controller;
        AppGridConfig config; // the favourites on, as by default
        controller.setConfig(&config);
        FavoritesGroupedModel *grouped = controller.favoritesGroupedModel();
        QTRY_VERIFY(controller.favoritesModel()->enabled());
        const QString rc = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + QStringLiteral("/appgridrc");
        auto otherConfig = KSharedConfig::openConfig(rc, KConfig::NoGlobals);
        LaunchStateStore other(otherConfig);
        const QString theirs = QStringLiteral("theirs");
        FavoritesFolderLogic::Layout withTheirs = FavoritesFolderLogic::createFolder(other.favoriteArrangement(), theirs, {}, QStringLiteral("Theirs"));
        other.setFavoriteArrangement(withTheirs);
        const QString made = grouped->createEmptyFolder(QStringLiteral("Made"));
        KConfig file(QStringLiteral("appgridrc"), KConfig::SimpleConfig);
        const QStringList tokens = file.group(QStringLiteral("General")).readEntry("favoriteLayout", QStringList());
        QVERIFY2(tokens.contains(FavoritesFolderLogic::folderToken(theirs)), qPrintable(tokens.join(QLatin1Char(' '))));
        QVERIFY2(tokens.contains(FavoritesFolderLogic::folderToken(made)), qPrintable(tokens.join(QLatin1Char(' '))));
        grouped->ungroupFolder(theirs);
        grouped->ungroupFolder(made);
    }

    // Two views in one process - two Panel widgets in plasmashell - are
    // views of one core (#243): one KActivities client, one launch state,
    // one FavoritesStore, so an edit in one is in the other at once, with
    // no file in between; what a view has of its own (an open folder)
    // stays its own. The core goes with the last view.
    void twoViewsInAProcessShareOneCore()
    {
        std::weak_ptr<AppGridCore> core;
        {
            AppGridController one;
            AppGridConfig oneConfig; // the favourites on, as by default
            one.setConfig(&oneConfig);
            QTRY_VERIFY(one.menuTreeModel()->rowCount() > 0);
            // Made after the menu scan: it has the menu all the same.
            AppGridController two;
            AppGridConfig twoConfig; // the favourites on, as by default
            two.setConfig(&twoConfig);
            QCOMPARE(two.menuTreeModel()->rowCount(), one.menuTreeModel()->rowCount());
            QCOMPARE(two.categoryList(), one.categoryList());
            core = AppGridCore::shared();
            QVERIFY(!core.expired());
            QCOMPARE(one.favoritesModel(), two.favoritesModel());
            QCOMPARE(one.launchState(), two.launchState());
            QVERIFY(one.favoritesGroupedModel() != two.favoritesGroupedModel());
            QVERIFY(one.appsModel() != two.appsModel());
            QTRY_VERIFY(one.favoritesModel()->enabled());
            const QString id = one.favoritesGroupedModel()->createEmptyFolder(QStringLiteral("Shared"));
            QVERIFY(two.favoritesGroupedModel()->indexOfFolder(id) >= 0); // at once
            one.favoritesGroupedModel()->resetToRoot();
            two.favoritesGroupedModel()->resetToRoot();
            one.favoritesGroupedModel()->enterFolder(id);
            QVERIFY(one.favoritesGroupedModel()->canGoBack());
            QVERIFY(!two.favoritesGroupedModel()->canGoBack());
            one.favoritesGroupedModel()->resetToRoot();
            one.favoritesGroupedModel()->ungroupFolder(id);
            QCOMPARE(two.favoritesGroupedModel()->indexOfFolder(id), -1);
        }
        QVERIFY(core.expired());
    }

    // Mirroring the arrangement into KActivities moves rows there one by one;
    // each move was a rowsMoved, a store update and a rebuild of every view,
    // inside the store's own edit. Now the mirror runs after the edit, and
    // the store hears of the moves once (review 2026-12-18).
    void mirroringTheOrderIsOneUpdate()
    {
        AppGridController controller;
        AppGridConfig config; // the favourites on, as by default
        controller.setConfig(&config);
        FavoritesGroupedModel *grouped = controller.favoritesGroupedModel();
        AppGridFavoritesModel *favorites = controller.favoritesModel();
        QTRY_VERIFY(favorites->enabled());
        for (const QString &id : favorites->favoriteIds()) {
            grouped->removeFavorite(id);
        }
        QTRY_VERIFY(favorites->favoriteIds().isEmpty());
        QStringList files;
        for (int i = 0; i < 5; ++i) {
            files.append(QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + QStringLiteral("/mirror-%1.txt").arg(i));
            QFile file(files.last());
            QVERIFY(file.open(QIODevice::WriteOnly));
        }
        grouped->addFavorites(files);
        QTRY_COMPARE(favorites->favoriteIds().size(), 5);
        QTest::qWait(300); // the confirmation's mirror done
        FavoritesFolderLogic::Layout reversed = grouped->layout();
        std::reverse(reversed.tokens.begin(), reversed.tokens.end());
        QSignalSpy changed(grouped->store(), &FavoritesStore::changed);
        QVERIFY(grouped->store()->arrange(reversed));
        QStringList expected;
        for (const QString &token : reversed.tokens) {
            // This test's files: folders and apps of earlier tests stay.
            if (files.contains(FavoritesFolderLogic::tokenPayload(token))) {
                expected.append(FavoritesFolderLogic::tokenPayload(token));
            }
        }
        QTRY_COMPARE(favorites->favoriteIds(), expected);
        QTest::qWait(300);
        QVERIFY2(changed.count() <= 2, qPrintable(QString::number(changed.count()))); // the edit, the one sync
        for (const QString &id : favorites->favoriteIds()) {
            grouped->removeFavorite(id);
        }
        QTRY_VERIFY(favorites->favoriteIds().isEmpty());
    }
};

QTEST_MAIN(TestControllerPersist)
#include "test_controllerpersist.moc"
