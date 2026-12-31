/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Unit tests for FrecencyScoring, the pure reading of KActivities resources
    AppUsageProvider does, tested without a live KAStats database. Pins rank
    ordering, the org.kde. dual-spelling indexing, the never-demote-on-
    collision rule, prefix filtering, the used set and the recents.
*/

#include <QTest>

#include "usage/frecencyscoring.h"

class TestFrecencyScoring : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    // The other spelling, both ways (review 2026-12-13, B11-DS).
    void otherKdeSpellingBothWays()
    {
        QCOMPARE(FrecencyScoring::otherKdeSpelling(QStringLiteral("org.kde.kate.desktop")), QStringLiteral("kate.desktop"));
        QCOMPARE(FrecencyScoring::otherKdeSpelling(QStringLiteral("kate.desktop")), QStringLiteral("org.kde.kate.desktop"));
    }

    void rankScoreTopRowHighest();
    void indexesBothKdeSpellings();
    void neverDemotesHigherScore();
    void skipsNonApplicationResources();
    void actionCountsForItsApp();
    void emptyInputYieldsEmptyMap();

    // What the used-apps set is made of, as a pure function beside the scores
    // (review 2026-12-14 second round, B8-DS): each app under both its
    // spellings, an action as its app.
    void usedFromResourcesTakesAppsAndActions()
    {
        const QSet<QString> used = FrecencyScoring::usedFromResources({
            QStringLiteral("applications:kate.desktop"),
            QStringLiteral("applications:foo.desktop?action=new"),
            QStringLiteral("applications:"),
        });
        QCOMPARE(used,
                 (QSet<QString>{QStringLiteral("kate.desktop"),
                                QStringLiteral("org.kde.kate.desktop"),
                                QStringLiteral("foo.desktop"),
                                QStringLiteral("org.kde.foo.desktop")}));
        QVERIFY(FrecencyScoring::usedFromResources({}).isEmpty());
    }

    // kactivitymanagerd stores a score as of the resource's last use; an
    // app left for months kept its old score and outranked the one just
    // launched (#242 hand test). Compared as of one time: by use, decayed.
    void byScoreNowDecaysTheStaleScores()
    {
        constexpr qint64 day = 24 * 60 * 60;
        const qint64 now = 1800000000;
        const auto order = FrecencyScoring::byScoreNow({
            {QStringLiteral("applications:stale.desktop"), 30.0, now - 71 * day}, // ~3.3 now
            {QStringLiteral("applications:week.desktop"), 20.0, now - 10 * day}, // ~14.6 now
            {QStringLiteral("applications:fresh.desktop"), 5.0, now},
            {QStringLiteral("applications:never.desktop"), 0.0, now},
        });
        QCOMPARE(order,
                 (QStringList{QStringLiteral("applications:week.desktop"),
                              QStringLiteral("applications:fresh.desktop"),
                              QStringLiteral("applications:stale.desktop"),
                              QStringLiteral("applications:never.desktop")}));
        QVERIFY(FrecencyScoring::byScoreNow({}).isEmpty());
    }

    // kamd stores 0 for a use it has not counted yet - an app's first
    // launch. It counts as one use at that time: above an old use that has
    // faded below one, an old uncounted use faded with it.
    void byScoreNowCountsAnUncountedUseAsOne()
    {
        constexpr qint64 day = 24 * 60 * 60;
        const qint64 now = 1800000000;
        const auto order = FrecencyScoring::byScoreNow({
            {QStringLiteral("applications:oldzero.desktop"), 0.0, now - 100 * day}, // ~0.04 now
            {QStringLiteral("applications:faded.desktop"), 2.0, now - 40 * day}, // ~0.57 now
            {QStringLiteral("applications:first.desktop"), 0.0, now}, // 1
        });
        QCOMPARE(order,
                 (QStringList{QStringLiteral("applications:first.desktop"),
                              QStringLiteral("applications:faded.desktop"),
                              QStringLiteral("applications:oldzero.desktop")}));
    }

    // The recents row's list (#242): in KActivities' order, each app once -
    // an action launch as its app, either KDE spelling as the one first
    // seen - and nothing that is no app.
    void recentFromResourcesKeepsOrderOncePerApp()
    {
        const QStringList recent = FrecencyScoring::recentFromResources({
            QStringLiteral("applications:foo.desktop?action=new"),
            QStringLiteral("applications:kate.desktop"),
            QStringLiteral("file:///home/u/notes.txt"),
            QStringLiteral("applications:foo.desktop"),
            QStringLiteral("applications:org.kde.kate.desktop"),
            QStringLiteral("applications:"),
            QStringLiteral("applications:bar.desktop"),
        });
        QCOMPARE(recent, (QStringList{QStringLiteral("foo.desktop"), QStringLiteral("kate.desktop"), QStringLiteral("bar.desktop")}));
        QVERIFY(FrecencyScoring::recentFromResources({}).isEmpty());
    }

    // An app run by the path of its .desktop file - outside the menu - is
    // spelt as the favourites spell it, the scheme kept: bare, the path is
    // the document there, and the recents took a favourite for another
    // app (#243). A menu app's id and an action's app as ever.
    void anAppByPathKeepsItsScheme()
    {
        QCOMPARE(FrecencyScoring::appIdOf(QStringLiteral("applications:/opt/tool/tool.desktop")), QStringLiteral("applications:/opt/tool/tool.desktop"));
        QCOMPARE(FrecencyScoring::appIdOf(QStringLiteral("applications:org.kde.kate.desktop")), QStringLiteral("org.kde.kate.desktop"));
        QCOMPARE(FrecencyScoring::appIdOf(QStringLiteral("applications:foo.desktop?action=new")), QStringLiteral("foo.desktop"));
        QVERIFY(FrecencyScoring::appIdOf(QStringLiteral("file:///home/u/notes.txt")).isEmpty());
        QCOMPARE(FrecencyScoring::recentFromResources({QStringLiteral("applications:/opt/tool/tool.desktop")}),
                 QStringList{QStringLiteral("applications:/opt/tool/tool.desktop")});
    }
};

void TestFrecencyScoring::rankScoreTopRowHighest()
{
    const auto s = FrecencyScoring::scoresFromResources({
        QStringLiteral("applications:a.desktop"),
        QStringLiteral("applications:b.desktop"),
        QStringLiteral("applications:c.desktop"),
    });
    // Top row scores `count` (3), last scores 1.
    QCOMPARE(s.value(QStringLiteral("a.desktop")), 3);
    QCOMPARE(s.value(QStringLiteral("b.desktop")), 2);
    QCOMPARE(s.value(QStringLiteral("c.desktop")), 1);
}

void TestFrecencyScoring::indexesBothKdeSpellings()
{
    const auto s = FrecencyScoring::scoresFromResources({
        QStringLiteral("applications:org.kde.konsole.desktop"),
        QStringLiteral("applications:firefox.desktop"),
    });
    // org.kde.* row indexed under both the full and the bare spelling.
    QCOMPARE(s.value(QStringLiteral("org.kde.konsole.desktop")), 2);
    QCOMPARE(s.value(QStringLiteral("konsole.desktop")), 2);
    // bare row indexed under both the bare and the synthesised org.kde. form.
    QCOMPARE(s.value(QStringLiteral("firefox.desktop")), 1);
    QCOMPARE(s.value(QStringLiteral("org.kde.firefox.desktop")), 1);
}

void TestFrecencyScoring::neverDemotesHigherScore()
{
    // Two rows normalise to the same bare key "konsole.desktop": the higher
    // (earlier) row's score must win, not the later, lower one.
    const auto s = FrecencyScoring::scoresFromResources({
        QStringLiteral("applications:org.kde.konsole.desktop"), // score 2 → konsole.desktop
        QStringLiteral("applications:konsole.desktop"), // score 1 → konsole.desktop
    });
    QCOMPARE(s.value(QStringLiteral("konsole.desktop")), 2);
}

void TestFrecencyScoring::skipsNonApplicationResources()
{
    const auto s = FrecencyScoring::scoresFromResources({
        QStringLiteral("file:///home/u/doc.txt"),
        QStringLiteral("applications:a.desktop"),
    });
    QVERIFY(!s.contains(QStringLiteral("doc.txt")));
    // count is 2, the application row is at index 1 → score 2 - 1 = 1.
    QCOMPARE(s.value(QStringLiteral("a.desktop")), 1);
}

void TestFrecencyScoring::actionCountsForItsApp()
{
    const auto s = FrecencyScoring::scoresFromResources({
        QStringLiteral("applications:firefox.desktop?action=new-private-window"),
        QStringLiteral("applications:org.kde.kate.desktop"),
        QStringLiteral("applications:firefox.desktop"),
    });
    // The action's top row lifts its app; its own row never demotes it.
    QCOMPARE(s.value(QStringLiteral("firefox.desktop")), 3);
    QCOMPARE(s.value(QStringLiteral("kate.desktop")), 2);
    for (auto it = s.cbegin(); it != s.cend(); ++it) {
        QVERIFY2(!it.key().contains(QLatin1Char('?')), qPrintable(it.key()));
    }
}

void TestFrecencyScoring::emptyInputYieldsEmptyMap()
{
    QVERIFY(FrecencyScoring::scoresFromResources({}).isEmpty());
}

QTEST_GUILESS_MAIN(TestFrecencyScoring)
#include "test_frecency_scoring.moc"
