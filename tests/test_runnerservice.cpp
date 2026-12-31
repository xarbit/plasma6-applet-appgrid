/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    RunnerService: which favourite a KRunner result is, and a row outside
    the results (review 2026-12-14, B9-DS).
*/

#include <QSignalSpy>
#include <QStandardPaths>
#include <QTest>

#include "search/runnerservice.h"

#include <KRunner/ResultsModel>
#include <KRunner/RunnerManager>

class TestRunnerService : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase()
    {
        QStandardPaths::setTestModeEnabled(true); // its own krunnerrc
    }

    void favoriteIdFor_data()
    {
        QTest::addColumn<QVariant>("data");
        QTest::addColumn<QList<QUrl>>("urls");
        QTest::addColumn<QString>("expected");

        QTest::newRow("an app") << QVariant(QUrl(QStringLiteral("applications:org.kde.kate.desktop"))) << QList<QUrl>{}
                                << QStringLiteral("applications:org.kde.kate.desktop");
        QTest::newRow("a jump-list action keeps its query") << QVariant(QUrl(QStringLiteral("applications:org.kde.kate.desktop?action=new"))) << QList<QUrl>{}
                                                            << QStringLiteral("applications:org.kde.kate.desktop?action=new");
        QTest::newRow("a local file") << QVariant() << QList<QUrl>{QUrl::fromLocalFile(QStringLiteral("/home/u/notes.txt"))}
                                      << QStringLiteral("file:///home/u/notes.txt");
        QTest::newRow("a .desktop file is no document")
            << QVariant() << QList<QUrl>{QUrl::fromLocalFile(QStringLiteral("/usr/share/applications/kate.desktop"))} << QString();
        QTest::newRow("a web page") << QVariant() << QList<QUrl>{QUrl(QStringLiteral("https://kde.org"))} << QString();
        QTest::newRow("a calculator answer") << QVariant(QStringLiteral("5")) << QList<QUrl>{} << QString();
    }

    void favoriteIdFor()
    {
        QFETCH(QVariant, data);
        QFETCH(QList<QUrl>, urls);
        QFETCH(QString, expected);
        QCOMPARE(RunnerService::favoriteIdFor(data, urls), expected);
    }

    // The result models find KRunner's roles by name, and their tests build
    // sources with the names assumed: the real model has to use them.
    void krunnersRoleNamesAreTheOnesLookedUp()
    {
        if (!qEnvironmentVariableIsSet("APPGRID_TEST_PRIVATE_BUS")) {
            QSKIP("makes KRunner's model: run through run-with-activities.sh");
        }
        using KRunner::ResultsModel;
        RunnerService service;
        service.setAllowedRunners({QStringLiteral("appgrid-test-no-runner")});
        service.setEnabled(true);
        service.setQuery(QStringLiteral("fire"), false); // the model is made on demand
        KRunner::ResultsModel *results = service.resultsModel();
        QVERIFY(results);

        const QHash<int, QByteArray> names = results->roleNames();
        QCOMPARE(names.value(ResultsModel::CategoryRole), QByteArray("category"));
        QCOMPARE(names.value(ResultsModel::SubtextRole), QByteArray("subtext"));
        QCOMPARE(names.value(ResultsModel::ActionsRole), QByteArray("actions"));
        QCOMPARE(names.value(ResultsModel::MultiLineRole), QByteArray("multiLine"));
        QCOMPARE(names.value(ResultsModel::UrlsRole), QByteArray("urls"));
    }

    // What the runners are asked, and when (review 2026-12-14, R1-DS (B):
    // the QML pipeline's until then).
    void theQueryHasALeadingEdgeAndADebounce()
    {
        // No runner runs (below); still only on a private bus, so a KRunner
        // that ignored the allowed list could not reach the user's session.
        if (!qEnvironmentVariableIsSet("APPGRID_TEST_PRIVATE_BUS")) {
            QSKIP("queries KRunner: run through run-with-activities.sh");
        }
        RunnerService service;
        // No runner allowed: the query string is all this test reads, and
        // no installed runner may run - a D-Bus one would be asked on the
        // session bus.
        service.setAllowedRunners({QStringLiteral("appgrid-test-no-runner")});
        service.setQuery(QStringLiteral("fire"), false);
        QVERIFY2(!service.resultsModel(), "KDE's search off: nothing made");
        service.setEnabled(true);
        KRunner::ResultsModel *results = service.resultsModel();
        QVERIFY(results);
        QCOMPARE(results->queryString(), QStringLiteral("fire")); // at once, with text in the field

        service.setQuery(QString(), false);
        QCOMPARE(results->queryString(), QString());
        service.setQuery(QStringLiteral("f"), false);
        QCOMPARE(results->queryString(), QStringLiteral("f")); // a fresh query: the leading edge
        service.setQuery(QStringLiteral("fi"), false);
        QCOMPARE(results->queryString(), QStringLiteral("f")); // then the debounce
        QVERIFY2(service.busy(), "held by the debounce: on its way (B4)");
        QTRY_COMPARE(results->queryString(), QStringLiteral("fi"));
        // Held by the debounce, out at once when a key acts on the results
        // (review 2026-12-22, B6).
        service.setQuery(QStringLiteral("fir"), false);
        QCOMPARE(results->queryString(), QStringLiteral("fi"));
        service.flush();
        QCOMPARE(results->queryString(), QStringLiteral("fir"));
        service.flush();
        QCOMPARE(results->queryString(), QStringLiteral("fir"));

        service.setQuery(QStringLiteral("fir"), false);
        QVERIFY(service.busy());
        QSignalSpy busyChanged(&service, &RunnerService::busyChanged);
        service.setQuery(QString(), false); // cleared before the debounce ran
        QCOMPARE(results->queryString(), QString());
        // Not busy any more, and said so (review 2026-12-27, R2-GLM).
        QVERIFY(!service.busy());
        QVERIFY(busyChanged.count() >= 1);
        QTest::qWait(RunnerService::QueryDebounceMs * 2);
        QCOMPARE(results->queryString(), QString());

        service.setQuery(QStringLiteral("t:ls"), true);
        service.setQuery(QStringLiteral(" "), false);
        QTest::qWait(RunnerService::QueryDebounceMs * 2);
        QCOMPARE(results->queryString(), QString()); // a prefix, a blank: no runner

        // Switched off: the results and their runners go at once.
        service.setQuery(QStringLiteral("fire"), false);
        service.setEnabled(false);
        QVERIFY(!service.resultsModel());
        QVERIFY(!service.busy());
    }

    // Not searched for a while: the runners go, and the next query makes
    // them again (owner 2026-12-20: no memory for an unused search).
    void theRunnersGoWhenNotUsed()
    {
        if (!qEnvironmentVariableIsSet("APPGRID_TEST_PRIVATE_BUS")) {
            QSKIP("queries KRunner: run through run-with-activities.sh");
        }
        RunnerService service;
        service.setAllowedRunners({QStringLiteral("appgrid-test-no-runner")});
        service.setReleaseAfter(100);
        service.setEnabled(true);
        service.setQuery(QStringLiteral("fire"), false);
        QVERIFY(service.resultsModel());
        // Not while the search shows its results: they would go with them.
        QTest::qWait(400);
        QVERIFY(service.resultsModel());
        // Cleared (as the launcher's close clears it): then they go.
        service.setQuery(QString(), false);
        QTRY_VERIFY_WITH_TIMEOUT(!service.resultsModel(), 2000);
        service.setQuery(QStringLiteral("fired"), false);
        QTRY_VERIFY(service.resultsModel());
        QTRY_COMPARE(service.resultsModel()->queryString(), QStringLiteral("fired"));
    }

    void aRowOutsideTheResultsIsNothing()
    {
        RunnerService service;
        QCOMPARE(service.favoriteId(-1), QString());
        QCOMPARE(service.favoriteId(0), QString());
        QVERIFY(!service.run(0));
        QVERIFY(!service.runAction(5, 0));
    }
};

QTEST_MAIN(TestRunnerService)
#include "test_runnerservice.moc"
