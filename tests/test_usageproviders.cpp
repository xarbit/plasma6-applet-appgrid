/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    AppUsageProvider against a real kactivitymanagerd (a private bus, a
    throwaway home: run-with-activities.sh): a launch reported the way
    LaunchService reports it makes the app used, scored and recent (review
    2026-12-14, B7-GLM; #242); Forget takes it out; the scores and recents
    follow the activity setting.
*/

#include <PlasmaActivities/Consumer>
#include <PlasmaActivities/Controller>
#include <PlasmaActivities/ResourceInstance>
#include <QDateTime>
#include <QSignalSpy>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QStandardPaths>
#include <QTest>
#include <QUrl>

#include "appusage.h"

namespace
{
QString uniqueId(const QString &what)
{
    return QStringLiteral("org.example.%1-%2.desktop").arg(what).arg(QCoreApplication::applicationPid());
}

// As LaunchService::launch reports a launch.
void launch(const QString &id)
{
    KActivities::ResourceInstance::notifyAccessed(QUrl(QStringLiteral("applications:") + id), QStringLiteral("dev.xarbit.appgrid"));
}

// A score another launcher left, written as kactivitymanagerd keeps it: a
// short test gets none of its own (kamd scores a use late).
bool storeScore(const QString &activity, const QString &agent, const QString &id, double score)
{
    const QString connection = QStringLiteral("appgrid-test-kamd");
    bool ok = false;
    {
        QSqlDatabase db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connection);
        db.setDatabaseName(QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + QStringLiteral("/kactivitymanagerd/resources/database"));
        if (db.open()) {
            QSqlQuery insert(db);
            insert.prepare(
                QStringLiteral("INSERT INTO ResourceScoreCache (usedActivity, initiatingAgent, targettedResource, scoreType, cachedScore, "
                               "firstUpdate, lastUpdate) VALUES (?, ?, ?, 0, ?, ?, ?)"));
            const qint64 now = QDateTime::currentSecsSinceEpoch();
            for (const QVariant &value :
                 {QVariant(activity), QVariant(agent), QVariant(QStringLiteral("applications:") + id), QVariant(score), QVariant(now), QVariant(now)}) {
                insert.addBindValue(value);
            }
            ok = insert.exec();
        }
    }
    QSqlDatabase::removeDatabase(connection);
    return ok;
}

// The scores as the launcher's next open reads them.
const QHash<QString, int> &scoresOnOpen(AppUsage &usage)
{
    usage.refresh();
    return usage.scores();
}
}

class TestUsageProviders : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase()
    {
        if (!qEnvironmentVariableIsSet("APPGRID_TEST_PRIVATE_BUS")) {
            QSKIP("talks to kactivitymanagerd: run through run-with-activities.sh");
        }
        // Usage is recorded per activity: wait for kamd to have one.
        KActivities::Consumer activities;
        QTRY_COMPARE_WITH_TIMEOUT(activities.serviceStatus(), KActivities::Consumer::Running, 10000);
        QTRY_VERIFY_WITH_TIMEOUT(!activities.currentActivity().isEmpty(), 10000);
    }

    void aLaunchMakesTheAppUsedScoredAndRecent()
    {
        AppUsageProvider usage;
        usage.setUsedEnabled(true);
        usage.setHistoryEnabled(true);
        const QString id = uniqueId(QStringLiteral("usage"));
        QVERIFY(!usage.isUsed(id));
        launch(id);
        QTRY_VERIFY_WITH_TIMEOUT(usage.isUsed(id), 10000);
        QTRY_VERIFY_WITH_TIMEOUT(!usage.recent().isEmpty() && usage.recent().first() == id, 10000);
        QVERIFY(usage.isRecent(id));
        // Not while the launcher is seen: a quick reopen watched the grid
        // reorder as kamd took the launch in (#242 hand test).
        QTest::qWait(1000);
        QVERIFY(!usage.scores().contains(id));
        QVERIFY(scoresOnOpen(usage).value(id) > 0);
    }

    // The new-app badge switched off: which apps were ever used is not
    // read; on again, it is.
    void noUsedAppsWhileTheBadgeIsOff()
    {
        AppUsageProvider usage;
        const QString id = uniqueId(QStringLiteral("nobadge"));
        launch(id);
        QTest::qWait(1000);
        QVERIFY(!usage.isUsed(id));
        usage.setUsedEnabled(true);
        QTRY_VERIFY_WITH_TIMEOUT(usage.isUsed(id), 10000);
        usage.setUsedEnabled(false);
        QVERIFY(!usage.isUsed(id));
    }

    // The history switched off (General - Features): neither the recents
    // nor the scores are read - the badge's "used" is its own - and
    // on again they are back.
    void noHistoryWhileSwitchedOff()
    {
        AppUsageProvider usage;
        usage.setUsedEnabled(true);
        const QString id = uniqueId(QStringLiteral("nohistory"));
        launch(id);
        QTRY_VERIFY_WITH_TIMEOUT(usage.isUsed(id), 10000);
        usage.refresh();
        QVERIFY(usage.recent().isEmpty());
        QVERIFY(usage.scores().isEmpty());
        usage.setHistoryEnabled(true);
        QTRY_VERIFY_WITH_TIMEOUT(usage.isRecent(id), 10000);
        QTRY_VERIFY_WITH_TIMEOUT((usage.refresh(), usage.scores().value(id) > 0), 10000);
        usage.setHistoryEnabled(false);
        QVERIFY(usage.recent().isEmpty());
        QVERIFY(usage.scores().isEmpty());
    }

    // An app's score is its use from every launcher. KAStats' live model
    // replaced it with the one launcher's that reported a use: Dolphin, much
    // used from the task manager, fell to the bottom on its first launch
    // from AppGrid (#242 hand test).
    void aLaunchKeepsTheOtherLaunchersScore()
    {
        const QString activity = KActivities::Consumer().currentActivity();
        const QString much = uniqueId(QStringLiteral("much"));
        const QString less = uniqueId(QStringLiteral("less"));
        QVERIFY(storeScore(activity, QStringLiteral("org.kde.libtaskmanager"), much, 9.5));
        QVERIFY(storeScore(activity, QStringLiteral("org.kde.krunner"), much, 1.0));
        QVERIFY(storeScore(activity, QStringLiteral("org.kde.libtaskmanager"), less, 10.0));
        AppUsageProvider usage;
        usage.setUsedEnabled(true);
        usage.setHistoryEnabled(true);
        QTRY_VERIFY_WITH_TIMEOUT(usage.scores().value(much) > usage.scores().value(less), 10000);

        launch(much); // AppGrid's first: a row of its own, no score yet
        QTRY_VERIFY_WITH_TIMEOUT(!usage.recent().isEmpty() && usage.recent().first() == much, 10000);
        QTest::qWait(1000); // and whatever the live model makes of it
        QVERIFY(scoresOnOpen(usage).value(much) > usage.scores().value(less));
    }

    // Kickoff's "Forget Application": out of the recents and the scores
    // (#242). Another app's use stays.
    void forgetTakesOneAppOut()
    {
        AppUsageProvider usage;
        usage.setUsedEnabled(true);
        usage.setHistoryEnabled(true);
        const QString gone = uniqueId(QStringLiteral("forget"));
        const QString kept = uniqueId(QStringLiteral("kept"));
        launch(kept);
        launch(gone);
        QTRY_VERIFY_WITH_TIMEOUT(usage.isRecent(gone) && usage.isRecent(kept), 10000);
        usage.forget(gone);
        QTRY_VERIFY_WITH_TIMEOUT(!usage.isRecent(gone), 10000);
        QTRY_VERIFY_WITH_TIMEOUT(!scoresOnOpen(usage).contains(gone), 10000);
        QVERIFY(usage.isRecent(kept));
    }

    // KAStats' ResultModel loads a batch (50) at a time: every used app
    // counts, not the 50 first - one used long ago was taken for unused,
    // and the scores knew 50 apps of their 200 (#243, as the favourites).
    void moreThanABatchOfUsedApps()
    {
        const int many = 60;
        QStringList ids;
        for (int i = 0; i < many; ++i) {
            ids.append(uniqueId(QStringLiteral("many-%1").arg(i)));
            launch(ids.last());
        }
        QTest::qWait(3000); // the reports are D-Bus calls: until kamd has them
        AppUsageProvider usage; // a launcher started now
        usage.setUsedEnabled(true);
        usage.setHistoryEnabled(true);
        for (const QString &id : std::as_const(ids)) {
            QTRY_VERIFY2_WITH_TIMEOUT(usage.isUsed(id), qPrintable(id), 10000);
            QTRY_VERIFY2_WITH_TIMEOUT(scoresOnOpen(usage).value(id) > 0, qPrintable(id), 10000);
        }
    }

    // Per-activity on (#242, as the favourites' setting): another activity's
    // launches are not this one's recents; off, every activity's are. Which
    // apps were ever used spans all activities either way (the new-app
    // badge).
    void theActivitySettingScopesRecentsAndScores()
    {
        const QString id = uniqueId(QStringLiteral("elsewhere"));
        launch(id);
        AppUsageProvider usage;
        usage.setUsedEnabled(true);
        usage.setHistoryEnabled(true);
        QTRY_VERIFY_WITH_TIMEOUT(usage.isRecent(id), 10000);

        KActivities::Controller controller;
        const QString first = controller.currentActivity();
        auto added = controller.addActivity(QStringLiteral("AppGrid test"));
        QTRY_VERIFY_WITH_TIMEOUT(added.isFinished(), 10000);
        const QString other = added.result();
        QVERIFY(!other.isEmpty());
        auto switched = controller.setCurrentActivity(other);
        QTRY_VERIFY_WITH_TIMEOUT(switched.isFinished(), 10000);
        QTRY_COMPARE_WITH_TIMEOUT(controller.currentActivity(), other, 10000);

        usage.setActivityScoped(true);
        QTRY_VERIFY_WITH_TIMEOUT(!usage.isRecent(id), 10000);
        QVERIFY(!usage.scores().contains(id));
        QVERIFY(usage.isUsed(id));
        usage.setActivityScoped(false);
        QTRY_VERIFY_WITH_TIMEOUT(usage.isRecent(id), 10000);

        auto back = controller.setCurrentActivity(first);
        QTRY_VERIFY_WITH_TIMEOUT(back.isFinished(), 10000);
        auto removed = controller.removeActivity(other);
        QTRY_VERIFY_WITH_TIMEOUT(removed.isFinished(), 10000);
    }

    // Kickoff's "Forget All Applications". Last: it empties the database.
    void forgetAllEmptiesTheRecents()
    {
        AppUsageProvider usage;
        usage.setUsedEnabled(true);
        usage.setHistoryEnabled(true);
        launch(uniqueId(QStringLiteral("all")));
        QTRY_VERIFY_WITH_TIMEOUT(!usage.recent().isEmpty(), 10000);
        usage.forgetAll();
        QTRY_VERIFY_WITH_TIMEOUT(usage.recent().isEmpty(), 10000);
        QTRY_VERIFY_WITH_TIMEOUT(scoresOnOpen(usage).isEmpty(), 10000);
    }
};

QTEST_MAIN(TestUsageProviders)
#include "test_usageproviders.moc"
