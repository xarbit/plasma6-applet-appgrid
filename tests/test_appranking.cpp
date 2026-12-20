/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    AppRanking: the favourites keep their order, a search ranks by relevance
    with favourites, preferred and default apps and usage as tie-breaks, and
    the sort modes order by name or by use (KActivities' scores, #242).
*/

#include "apps/appranking.h"
#include "stubappmodel.h"

#include <QTest>

class TestAppRanking : public QObject
{
    Q_OBJECT

private:
    StubAppModel m_model;

    bool before(const AppRanking &ranking, int left, int right, const AppRanking::Order &order)
    {
        return ranking.lessThan(m_model.index(left, 0), m_model.index(right, 0), order);
    }

private Q_SLOTS:
    void init()
    {
        // Rows: 0 Alpha (Office), 1 Beta (Games), 2 Terminal Tool (System).
        m_model.setApps({
            {QStringLiteral("Alpha"), {}, {}, {QStringLiteral("Office")}, {}, QStringLiteral("a"), {}, {}, {}},
            {QStringLiteral("Beta"), {}, {}, {QStringLiteral("Games")}, {}, QStringLiteral("b"), {}, {}, {}},
            {QStringLiteral("Terminal Tool"), {}, {}, {QStringLiteral("System")}, QStringLiteral("Terminal"), QStringLiteral("t"), {}, {}, {}},
        });
    }

    void sortModes()
    {
        AppRanking ranking;
        QVERIFY(before(ranking, 0, 1, {}));
        AppRanking::Order mostUsed;
        mostUsed.sortMode = AppRanking::MostUsed;
        QVERIFY(before(ranking, 0, 1, mostUsed)); // no use: by name
        // Most used first, read live: no invalidate() needed, the scores are
        // not cached per row.
        QVERIFY(ranking.setFrecencyScores({{QStringLiteral("b"), 3}, {QStringLiteral("a"), 1}}));
        QVERIFY(before(ranking, 1, 0, mostUsed));
        QVERIFY(before(ranking, 1, 0, mostUsed));
        // The search setting does not touch the Most Used sort.
        QVERIFY(!ranking.useFrecency());
    }

    void favouritesKeepTheirOrder()
    {
        AppRanking ranking;
        QVERIFY(ranking.setFavorites({QStringLiteral("b"), QStringLiteral("a")}));
        QVERIFY(!ranking.setFavorites({QStringLiteral("b"), QStringLiteral("a")}));
        AppRanking::Order favourites;
        favourites.favoritesOnly = true;
        QVERIFY(before(ranking, 1, 0, favourites));
        QVERIFY(before(ranking, 0, 2, favourites)); // a non-favourite goes last
        favourites.favoritesAlphabetical = true;
        QVERIFY(before(ranking, 0, 1, favourites));
    }

    void searchRanksPreferredAppsFirst()
    {
        AppRanking ranking;
        AppRanking::Order search;
        search.query = AppSearch::Query::of(QStringLiteral("t"));
        // "Terminal Tool" starts with the query; Beta only contains it.
        QVERIFY(before(ranking, 2, 1, search));
        // Within the same tier, a preferred app outranks a default one.
        m_model.setApps({
            {QStringLiteral("Tea"), {}, {}, {}, {}, QStringLiteral("x"), {}, {}, {}},
            {QStringLiteral("Toast"), {}, {}, {}, {}, QStringLiteral("y"), {}, {}, {}},
        });
        ranking.invalidate();
        QVERIFY(before(ranking, 0, 1, search));
        QVERIFY(ranking.setDefaultApps({QStringLiteral("x")}));
        QVERIFY(ranking.setPreferredApps({QStringLiteral("y")}));
        QVERIFY(before(ranking, 1, 0, search));
    }

    void useBreaksSearchTiesWhenOn()
    {
        m_model.setApps({
            {QStringLiteral("Tea"), {}, {}, {}, {}, QStringLiteral("x"), {}, {}, {}},
            {QStringLiteral("Toast"), {}, {}, {}, {}, QStringLiteral("y"), {}, {}, {}},
        });
        AppRanking ranking;
        AppRanking::Order search;
        search.query = AppSearch::Query::of(QStringLiteral("t"));
        QVERIFY(ranking.setFrecencyScores({{QStringLiteral("x"), 1}, {QStringLiteral("y"), 5}}));
        QVERIFY(before(ranking, 0, 1, search)); // off: by name
        QVERIFY(ranking.setUseFrecency(true));
        QVERIFY(before(ranking, 1, 0, search)); // on: the more used first
    }
};

QTEST_GUILESS_MAIN(TestAppRanking)

#include "test_appranking.moc"
