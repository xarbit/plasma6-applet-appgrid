/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    The two KActivities usage views against a real kactivitymanagerd (a
    private bus, a throwaway home: run-with-activities.sh): a launch
    reported the way LaunchService reports it makes the app "used" and
    gives it a frecency score (review 2026-12-14, B7-GLM).
*/

#include <PlasmaActivities/Consumer>
#include <PlasmaActivities/ResourceInstance>
#include <QSignalSpy>
#include <QTest>
#include <QUrl>

#include "frecencyprovider.h"
#include "usedappsprovider.h"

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

    void aLaunchMakesTheAppUsedAndScored()
    {
        UsedAppsProvider used;
        FrecencyProvider frecency;
        frecency.setEnabled(true);
        const QString id = QStringLiteral("org.example.usage-%1.desktop").arg(QCoreApplication::applicationPid());
        QVERIFY(!used.isUsed(id));

        // As LaunchService::launch reports a launch.
        KActivities::ResourceInstance::notifyAccessed(QUrl(QStringLiteral("applications:") + id), QStringLiteral("dev.xarbit.appgrid"));

        QTRY_VERIFY_WITH_TIMEOUT(used.isUsed(id), 10000);
        QTRY_VERIFY_WITH_TIMEOUT(frecency.scores().value(id) > 0, 10000);

        // Off, the frecency query stops and its scores go, announced; on
        // again, they come back from the database (the shared KAStats reader,
        // review 2026-12-14 second round, B8-DS).
        QSignalSpy changed(&frecency, &FrecencyProvider::scoresChanged);
        frecency.setEnabled(false);
        QVERIFY(frecency.scores().isEmpty());
        QCOMPARE(changed.count(), 1);
        frecency.setEnabled(true);
        QTRY_VERIFY_WITH_TIMEOUT(frecency.scores().value(id) > 0, 10000);
        QVERIFY(used.isUsed(id));
    }
};

QTEST_MAIN(TestUsageProviders)
#include "test_usageproviders.moc"
