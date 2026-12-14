/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    RunnerService: which favourite a KRunner result is, and a row outside
    the results (review 2026-12-14, B9-DS).
*/

#include <QStandardPaths>
#include <QTest>

#include "runnerservice.h"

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
