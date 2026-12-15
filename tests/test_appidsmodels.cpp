/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    The app-id list models. HiddenAppsModel: one row per hidden app from the
    store, following it live; the filter narrows by name or id without
    touching the store; unhide and unhide-all change the store.
    RecentAppsModel: the recents, most recent first, following the store,
    without apps that do not resolve (uninstalled) or are hidden; the store
    keeps them, so an app that comes back shows again.
*/

#include "appresolver.h"
#include "hiddenappsmodel.h"
#include "installsource.h"
#include "launchstatestore.h"
#include "recentappsmodel.h"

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
        KSycoca::self()->ensureCacheValid();
    }

    void cleanupTestCase()
    {
        QFile::remove(m_recentDesktopFile);
        QFile::remove(m_otherDesktopFile);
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
        // Nothing resolves these ids: the name falls back to the id.
        QCOMPARE(model.data(model.index(0), HiddenAppsModel::NameRole).toString(), QStringLiteral("appgrid-test-a.desktop"));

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

    void recentsFollowTheStore()
    {
        const QString recent = QStringLiteral("appgrid-test-recent.desktop");
        const QString other = QStringLiteral("appgrid-test-other.desktop");
        LaunchStateStore store(KSharedConfig::openConfig(QString(), KConfig::SimpleConfig));
        RecentAppsModel model;
        // The model contract, checked on every change (review 2026-12-14, A6-DS).
        QAbstractItemModelTester tester(&model, QAbstractItemModelTester::FailureReportingMode::QtTest);
        model.setLaunchState(&store);
        QCOMPARE(model.rowCount(), 0);
        store.recordLaunch(recent);
        store.recordLaunch(QStringLiteral("appgrid-test-missing.desktop"));
        store.recordLaunch(other);
        // Most recent first; the id nothing resolves is not shown, but stored.
        QCOMPARE(ids(model), QStringList({other, recent}));
        QCOMPARE(model.storageIdAt(1), recent);
        QCOMPARE(model.storageIdAt(2), QString());
        QCOMPARE(store.recentApps().size(), 3);
        model.setLaunchState(nullptr);
        QCOMPARE(model.rowCount(), 0);
    }

    // A hidden app leaves the row (it would offer "Unhide Application" there)
    // and comes back when unhidden.
    // The limit is what the row shows; the store's history stays whole.
    void limitCutsTheRowNotTheHistory()
    {
        const QString recent = QStringLiteral("appgrid-test-recent.desktop");
        const QString other = QStringLiteral("appgrid-test-other.desktop");
        LaunchStateStore store(KSharedConfig::openConfig(QString(), KConfig::SimpleConfig));
        RecentAppsModel model;
        // The model contract, checked on every change (review 2026-12-14, A6-DS).
        QAbstractItemModelTester tester(&model, QAbstractItemModelTester::FailureReportingMode::QtTest);
        model.setLaunchState(&store);
        store.recordLaunch(recent);
        store.recordLaunch(other);
        QSignalSpy limit(&model, &RecentAppsModel::limitChanged);
        model.setLimit(1);
        QCOMPARE(ids(model), QStringList{other});
        QCOMPARE(store.recentApps().size(), 2);
        model.setLimit(0);
        QCOMPARE(ids(model), (QStringList{other, recent}));
        QCOMPARE(limit.count(), 2);
    }

    void hiddenRecentLeavesTheRow()
    {
        const QString recent = QStringLiteral("appgrid-test-recent.desktop");
        const QString other = QStringLiteral("appgrid-test-other.desktop");
        LaunchStateStore store(KSharedConfig::openConfig(QString(), KConfig::SimpleConfig));
        RecentAppsModel model;
        // The model contract, checked on every change (review 2026-12-14, A6-DS).
        QAbstractItemModelTester tester(&model, QAbstractItemModelTester::FailureReportingMode::QtTest);
        model.setLaunchState(&store);
        store.recordLaunch(recent);
        store.recordLaunch(other);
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

    // Launches the row does not show (uninstalled here; hidden apps and
    // favourites alike) do not push a shown one out of the history: it keeps
    // more than any row shows (review 2026-12-14 second round, C14-DS - at
    // 30 a full row came out short).
    void unshownLaunchesLeaveTheRowFull()
    {
        const QString recent = QStringLiteral("appgrid-test-recent.desktop");
        LaunchStateStore store(KSharedConfig::openConfig(QString(), KConfig::SimpleConfig));
        RecentAppsModel model;
        model.setLaunchState(&store);
        store.recordLaunch(recent);
        for (int i = 0; i < LaunchStateStore::RecentRowMax; ++i) {
            store.recordLaunch(QStringLiteral("appgrid-test-gone-%1.desktop").arg(i));
        }
        QCOMPARE(ids(model), QStringList({recent}));
    }

    // A hidden app's jump-list action is hidden too: the hidden list holds the
    // bare app id, the recent the action key (review 2026-12-14, C2-DS).
    void hiddenAppsActionLeavesTheRow()
    {
        const QString action = QStringLiteral("appgrid-test-recent.desktop?action=new");
        LaunchStateStore store(KSharedConfig::openConfig(QString(), KConfig::SimpleConfig));
        RecentAppsModel model;
        // The model contract, checked on every change (review 2026-12-14, A6-DS).
        QAbstractItemModelTester tester(&model, QAbstractItemModelTester::FailureReportingMode::QtTest);
        model.setLaunchState(&store);
        store.recordLaunch(action);
        QCOMPARE(ids(model), QStringList({action}));
        store.setHiddenApps({QStringLiteral("appgrid-test-recent.desktop")});
        QCOMPARE(ids(model), QStringList());
    }

    // The .desktop file of a recent app is removed (a browser deleting its web
    // app): once KSycoca has rebuilt and announced it, the app leaves the row,
    // so the tiles and the views' keyboard index (which count this model)
    // agree. The store keeps it.
    void uninstalledRecentLeavesTheRow()
    {
        const QString id = QStringLiteral("appgrid-test-recent.desktop");
        LaunchStateStore store(KSharedConfig::openConfig(QString(), KConfig::SimpleConfig));
        RecentAppsModel model;
        // The model contract, checked on every change (review 2026-12-14, A6-DS).
        QAbstractItemModelTester tester(&model, QAbstractItemModelTester::FailureReportingMode::QtTest);
        model.setLaunchState(&store);
        store.recordLaunch(id);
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
        QCOMPARE(store.recentApps(), QStringList({id}));
    }
};

QTEST_GUILESS_MAIN(TestAppIdsModels)

#include "test_appidsmodels.moc"
