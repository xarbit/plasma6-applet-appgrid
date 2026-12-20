/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    The app-id list models. HiddenAppsModel: one row per hidden app from the
    store, following it live; the filter narrows by name or id without
    touching the store; unhide and unhide-all change the store.
    RecentAppsModel: the recents, most recent first, following AppUsage
    (KActivities, #242), without apps that do not resolve (uninstalled) or
    are hidden; KActivities keeps them, so an app that comes back shows
    again.
*/

#include "apps/appresolver.h"
#include "apps/installsource.h"
#include "state/hiddenappsmodel.h"
#include "state/launchstatestore.h"
#include "usage/appusage.h"
#include "usage/recentappsmodel.h"

#include <KService>
#include <KSharedConfig>
#include <KSycoca>

#include <QAbstractItemModelTester>
#include <QDir>
#include <QFile>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTest>

class TestAppIdsModels : public QObject
{
    Q_OBJECT

private:
    QString m_recentDesktopFile;
    QString m_otherDesktopFile;
    QString m_spelledDesktopFile;

    static QStringList ids(const AppIdsModel &model)
    {
        QStringList out;
        for (int row = 0; row < model.rowCount(); ++row) {
            out << model.data(model.index(row), AppIdsModel::StorageIdRole).toString();
        }
        return out;
    }

private Q_SLOTS:
    void initTestCase()
    {
        // Install the app before anything opens KSycoca, so its first load
        // already knows it.
        QStandardPaths::setTestModeEnabled(true);
        const QString dir = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + QStringLiteral("/applications");
        QVERIFY(QDir().mkpath(dir));
        m_recentDesktopFile = dir + QStringLiteral("/appgrid-test-recent.desktop");
        QFile file(m_recentDesktopFile);
        QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
        file.write(
            "[Desktop Entry]\nType=Application\nName=AppGrid Test Recent\nExec=true\nActions=new;\n\n"
            "[Desktop Action new]\nName=New Window\nExec=true\n");
        file.close();
        m_otherDesktopFile = dir + QStringLiteral("/appgrid-test-other.desktop");
        QFile other(m_otherDesktopFile);
        QVERIFY(other.open(QIODevice::WriteOnly | QIODevice::Truncate));
        other.write("[Desktop Entry]\nType=Application\nName=AppGrid Test Other\nExec=true\n");
        other.close();
        m_spelledDesktopFile = dir + QStringLiteral("/org.kde.appgrid-test-spelled.desktop");
        QFile spelled(m_spelledDesktopFile);
        QVERIFY(spelled.open(QIODevice::WriteOnly | QIODevice::Truncate));
        spelled.write("[Desktop Entry]\nType=Application\nName=AppGrid Test Spelled\nExec=true\n");
        spelled.close();
        KSycoca::self()->ensureCacheValid();
    }

    void cleanupTestCase()
    {
        QFile::remove(m_recentDesktopFile);
        QFile::remove(m_otherDesktopFile);
        QFile::remove(m_spelledDesktopFile);
    }

    void followsTheStore()
    {
        LaunchStateStore store(KSharedConfig::openConfig(QString(), KConfig::SimpleConfig));
        HiddenAppsModel model;
        // The model contract, checked on every change (review 2026-12-14, A6-DS).
        QAbstractItemModelTester tester(&model, QAbstractItemModelTester::FailureReportingMode::QtTest);
        QVERIFY(model.isEmpty());
        model.setLaunchState(&store);
        store.hide(QStringLiteral("appgrid-test-a.desktop"));
        store.hide(QStringLiteral("appgrid-test-b.desktop"));
        QCOMPARE(ids(model), QStringList({QStringLiteral("appgrid-test-a.desktop"), QStringLiteral("appgrid-test-b.desktop")}));
        // Nothing resolves these ids: the name falls back to the id, and
        // the row says the app is not installed.
        QCOMPARE(model.data(model.index(0), HiddenAppsModel::NameRole).toString(), QStringLiteral("appgrid-test-a.desktop"));
        QCOMPARE(model.data(model.index(0), HiddenAppsModel::InstalledRole).toBool(), false);
        QCOMPARE(model.roleNames().value(HiddenAppsModel::InstalledRole), QByteArray("installed"));
        store.hide(QStringLiteral("appgrid-test-recent.desktop"));
        QCOMPARE(model.data(model.index(2), HiddenAppsModel::InstalledRole).toBool(), true);
        store.unhide(QStringLiteral("appgrid-test-recent.desktop"));

        model.unhide(QStringLiteral("appgrid-test-a.desktop"));
        QCOMPARE(store.hiddenApps(), QStringList{QStringLiteral("appgrid-test-b.desktop")});
        QCOMPARE(model.rowCount(), 1);
        model.unhideAll();
        QVERIFY(store.hiddenApps().isEmpty());
        QVERIFY(model.isEmpty());
    }

    void filterNarrowsTheRowsOnly()
    {
        LaunchStateStore store(KSharedConfig::openConfig(QString(), KConfig::SimpleConfig));
        store.setHiddenApps({QStringLiteral("appgrid-test-kate.desktop"), QStringLiteral("appgrid-test-gimp.desktop")});
        HiddenAppsModel model;
        // The model contract, checked on every change (review 2026-12-14, A6-DS).
        QAbstractItemModelTester tester(&model, QAbstractItemModelTester::FailureReportingMode::QtTest);
        model.setLaunchState(&store);
        QSignalSpy count(&model, &HiddenAppsModel::countChanged);
        model.setFilter(QStringLiteral("GIMP"));
        QCOMPARE(ids(model), QStringList{QStringLiteral("appgrid-test-gimp.desktop")});
        QVERIFY(!model.isEmpty());
        QVERIFY(count.count() > 0);
        QCOMPARE(store.hiddenApps().size(), 2);
        model.setFilter(QStringLiteral("nothing"));
        QCOMPARE(model.rowCount(), 0);
        QVERIFY(!model.isEmpty());
        // The filter shows nothing; the last apps are unhidden elsewhere: no
        // row moves, but empty changes and says so (review 2026-12-13,
        // A1-GLM).
        QSignalSpy empty(&model, &HiddenAppsModel::emptyChanged);
        store.setHiddenApps({});
        QVERIFY(model.isEmpty());
        QCOMPARE(empty.count(), 1);
    }

    // count is a property: its notify signal fires on a change of the value,
    // not on every refresh (the hidden-apps filter refreshes per keystroke).
    void countChangedOnlyWhenTheCountChanges()
    {
        LaunchStateStore store(KSharedConfig::openConfig(QString(), KConfig::SimpleConfig));
        store.setHiddenApps({QStringLiteral("a.desktop"), QStringLiteral("b.desktop")});
        HiddenAppsModel model;
        // The model contract, checked on every change (review 2026-12-14, A6-DS).
        QAbstractItemModelTester tester(&model, QAbstractItemModelTester::FailureReportingMode::QtTest);
        model.setLaunchState(&store);
        QSignalSpy count(&model, &AppIdsModel::countChanged);
        model.setFilter(QStringLiteral("desktop")); // both still match
        QCOMPARE(count.count(), 0);
        model.setFilter(QStringLiteral("a.desk"));
        QCOMPARE(count.count(), 1);
    }

    void recentsFollowTheUsage()
    {
        const QString recent = QStringLiteral("appgrid-test-recent.desktop");
        const QString other = QStringLiteral("appgrid-test-other.desktop");
        AppUsage usage;
        RecentAppsModel model;
        // The model contract, checked on every change (review 2026-12-14, A6-DS).
        QAbstractItemModelTester tester(&model, QAbstractItemModelTester::FailureReportingMode::QtTest);
        model.setUsage(&usage);
        QCOMPARE(model.rowCount(), 0);
        usage.setRecent({other, QStringLiteral("appgrid-test-missing.desktop"), recent});
        // Most recent first; the id nothing resolves is not shown.
        QCOMPARE(ids(model), QStringList({other, recent}));
        QCOMPARE(model.storageIdAt(1), recent);
        QCOMPARE(model.storageIdAt(2), QString());
        model.setUsage(nullptr);
        QCOMPARE(model.rowCount(), 0);
    }

    // KActivities may hold the other spelling of a KDE app's id: the row
    // shows the app as the menu has it, once (#242).
    void aRecentInTheOtherSpellingShowsAsTheMenusApp()
    {
        const QString spelled = QStringLiteral("org.kde.appgrid-test-spelled.desktop");
        AppUsage usage;
        RecentAppsModel model;
        model.setUsage(&usage);
        usage.setRecent({QStringLiteral("appgrid-test-spelled.desktop")});
        QCOMPARE(ids(model), QStringList{spelled});
        // Both spellings recorded: the app once.
        usage.setRecent({QStringLiteral("appgrid-test-spelled.desktop"), spelled});
        QCOMPARE(ids(model), QStringList{spelled});
    }

    // The limit is what the row shows; the history stays whole.
    void limitCutsTheRowNotTheHistory()
    {
        const QString recent = QStringLiteral("appgrid-test-recent.desktop");
        const QString other = QStringLiteral("appgrid-test-other.desktop");
        AppUsage usage;
        RecentAppsModel model;
        // The model contract, checked on every change (review 2026-12-14, A6-DS).
        QAbstractItemModelTester tester(&model, QAbstractItemModelTester::FailureReportingMode::QtTest);
        model.setUsage(&usage);
        usage.setRecent({other, recent});
        QSignalSpy limit(&model, &RecentAppsModel::limitChanged);
        model.setLimit(1);
        QCOMPARE(ids(model), QStringList{other});
        model.setLimit(0);
        QCOMPARE(ids(model), (QStringList{other, recent}));
        QCOMPARE(limit.count(), 2);
    }

    // A hidden app leaves the row (it would offer "Unhide Application" there)
    // and comes back when unhidden.
    void hiddenRecentLeavesTheRow()
    {
        const QString recent = QStringLiteral("appgrid-test-recent.desktop");
        const QString other = QStringLiteral("appgrid-test-other.desktop");
        LaunchStateStore store(KSharedConfig::openConfig(QString(), KConfig::SimpleConfig));
        AppUsage usage;
        RecentAppsModel model;
        // The model contract, checked on every change (review 2026-12-14, A6-DS).
        QAbstractItemModelTester tester(&model, QAbstractItemModelTester::FailureReportingMode::QtTest);
        model.setUsage(&usage);
        model.setLaunchState(&store);
        usage.setRecent({other, recent});
        QSignalSpy count(&model, &AppIdsModel::countChanged);
        store.setHiddenApps({other});
        QCOMPARE(ids(model), QStringList({recent}));
        QVERIFY(count.count() > 0);
        store.setHiddenApps({});
        QCOMPARE(ids(model), QStringList({other, recent}));
    }

    // A jump action's fields are its app's, the install source too, as the
    // favourites grid's (AppFieldsCache) are: it was left empty (review
    // 2026-12-14 second round, A2-DS).
    void anActionCarriesItsAppsInstallSource()
    {
        const QVariantMap action = AppResolver::actionData(QStringLiteral("appgrid-test-recent.desktop?action=new"));
        QCOMPARE(action.value(QStringLiteral("name")).toString(), QStringLiteral("New Window"));
        QCOMPARE(action.value(QStringLiteral("installSource")).toString(),
                 InstallSource::of(KService::serviceByStorageId(QStringLiteral("appgrid-test-recent.desktop"))));
        QVERIFY(!action.value(QStringLiteral("installSource")).toString().isEmpty());
    }

    // The .desktop file of a recent app is removed (a browser deleting its web
    // app): once KSycoca has rebuilt and announced it, the app leaves the row,
    // so the tiles and the views' keyboard index (which count this model)
    // agree. KActivities keeps it.
    void uninstalledRecentLeavesTheRow()
    {
        const QString id = QStringLiteral("appgrid-test-recent.desktop");
        AppUsage usage;
        RecentAppsModel model;
        // The model contract, checked on every change (review 2026-12-14, A6-DS).
        QAbstractItemModelTester tester(&model, QAbstractItemModelTester::FailureReportingMode::QtTest);
        model.setUsage(&usage);
        usage.setRecent({id});
        QCOMPARE(model.data(model.index(0), AppIdsModel::NameRole).toString(), QStringLiteral("AppGrid Test Recent"));

        // KSycoca compares directory times to the second; remove the file in a
        // later second than the install so the rebuild sees it.
        QTest::qSleep(1100);
        QVERIFY(QFile::remove(m_recentDesktopFile));
        const auto rebuilt = [&id] {
            KSycoca::self()->ensureCacheValid();
            return !KService::serviceByStorageId(id);
        };
        QTRY_VERIFY(rebuilt());
        QTRY_COMPARE(model.rowCount(), 0);
        QCOMPARE(usage.recent(), QStringList({id}));
    }
};

QTEST_GUILESS_MAIN(TestAppIdsModels)

#include "test_appidsmodels.moc"
