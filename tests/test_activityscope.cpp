/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    ActivityScope: no activity while per-activity favourites are off, and a
    report on each change of that setting. Whether an activity manager runs
    depends on the machine, so what the scope is with it on isn't asserted.
*/

#include "favorites/activityscope.h"

#include <QSignalSpy>
#include <QTest>

class TestActivityScope : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void offMeansNoActivity()
    {
        ActivityScope scope;
        QVERIFY(!scope.isEnabled());
        QVERIFY(scope.activity().isEmpty());
    }

    void reportsEachChangeOfTheSetting()
    {
        ActivityScope scope;
        QSignalSpy changed(&scope, &ActivityScope::activityChanged);
        scope.setEnabled(true);
        scope.setEnabled(true);
        QCOMPARE(changed.count(), 1);
        scope.setEnabled(false);
        QCOMPARE(changed.count(), 2);
        QVERIFY(changed.last().at(0).toString().isEmpty());
    }

    // Once kactivitymanagerd runs, the scope settles on the current activity
    // and the activities are reported (review 2026-12-13, C12-DS).
    void settlesWhenTheServiceRuns()
    {
        if (!qEnvironmentVariableIsSet("APPGRID_TEST_PRIVATE_BUS")) {
            QSKIP("talks to kactivitymanagerd: run through run-with-activities.sh (private bus, throwaway home)");
        }
        ActivityScope scope;
        QSignalSpy changed(&scope, &ActivityScope::activityChanged);
        QSignalSpy activities(&scope, &ActivityScope::activitiesChanged);
        scope.setEnabled(true);
        QTRY_VERIFY_WITH_TIMEOUT(scope.isSettled(), 15000);
        QVERIFY(!scope.activity().isEmpty());
        QCOMPARE(changed.last().at(0).toString(), scope.activity());
        QTRY_VERIFY(!activities.isEmpty());
        QVERIFY(activities.last().at(0).toStringList().contains(scope.activity()));
    }
};

QTEST_GUILESS_MAIN(TestActivityScope)

#include "test_activityscope.moc"
