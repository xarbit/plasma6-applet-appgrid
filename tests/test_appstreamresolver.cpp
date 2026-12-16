/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    "Manage in Discover" resolves the AppStream id without blocking the GUI
    thread: the call returns at once, the answer comes later, and not at all
    once the asking object is gone.
*/

#include "appstreamresolver.h"

#include <QTest>

class TestAppStreamResolver : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void answersLaterNotInTheCall()
    {
        QObject context;
        bool answered = false;
        QString id = QStringLiteral("unset");
        AppStreamResolver::resolveAsync(QStringLiteral("appgrid-test-no-such-app.desktop"), &context, [&](const QString &result) {
            answered = true;
            id = result;
        });
        QVERIFY2(!answered, "the pool must not load inside the call");
        QTRY_VERIFY_WITH_TIMEOUT(answered, 60000);
        QVERIFY(id.isEmpty()); // no component for an unknown id
    }

    // Two quick asks share one load: each loaded its own pool - a few
    // hundred MB while AppStream rebuilds its cache - and two clicks on
    // "Manage in Discover" loaded two (review 2026-12-15, A10-SO (b)).
    void twoAsksShareOneLoad()
    {
        QObject context;
        int answers = 0;
        const auto count = [&](const QString &) {
            ++answers;
        };
        AppStreamResolver::resolveAsync(QStringLiteral("appgrid-test-a.desktop"), &context, count);
        AppStreamResolver::resolveAsync(QStringLiteral("appgrid-test-b.desktop"), &context, count);
        QCOMPARE(AppStreamResolver::loadsInFlight(), 1);
        QTRY_COMPARE_WITH_TIMEOUT(answers, 2, 60000);
        QTRY_COMPARE(AppStreamResolver::loadsInFlight(), 0);
    }

    void noAnswerOnceTheContextIsGone()
    {
        bool answered = false;
        {
            QObject context;
            AppStreamResolver::resolveAsync(QStringLiteral("appgrid-test-no-such-app.desktop"), &context, [&](const QString &) {
                answered = true;
            });
        }
        QTest::qWait(3000); // long enough for a warm load to finish
        QVERIFY(!answered);
    }
};

QTEST_GUILESS_MAIN(TestAppStreamResolver)

#include "test_appstreamresolver.moc"
