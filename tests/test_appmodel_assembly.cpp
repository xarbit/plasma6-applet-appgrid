/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Unit tests for AppModelAssembly::assemble — the dedup / category-merge /
    collation-sort extracted from AppModel::loadApplications so it can be tested
    without KService. Pins the behaviour the live model relies on.
*/

#include <QLocale>
#include <QScopeGuard>
#include <QTest>

#include "appmodelassembly.h"

namespace
{
AppEntry occ(const QString &name, const QString &storageId, const QStringList &categories = {})
{
    AppEntry e;
    e.name = name;
    e.storageId = storageId;
    e.categories = categories;
    return e;
}

QStringList names(const QVector<AppEntry> &apps)
{
    QStringList out;
    for (const auto &a : apps) {
        out << a.name;
    }
    return out;
}
}

class TestAppModelAssembly : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    void sortsCaseInsensitiveByName();
    void sortsNumbersByValueAndTiesByTheMenu();
    void firstOccurrenceWinsFields();
    void simpleModeDropsDuplicateWithoutMerging();
    void systemModeMergesCategoriesOfDuplicates();
    void collectsSortedUniqueCategories();
    void skipsEmptyStorageId();
    void emptyNameClaimsIdAndSuppressesLaterDuplicate();
    void systemModeKeepsTheMenuOrder();
    void flatBucketsFollowTheLocale();
    void orderLikeFollowsTheModelOrder();
};

void TestAppModelAssembly::sortsCaseInsensitiveByName()
{
    const auto r = AppModelAssembly::assemble(
        {
            occ(QStringLiteral("banana"), QStringLiteral("b")),
            occ(QStringLiteral("Apple"), QStringLiteral("a")),
            occ(QStringLiteral("cherry"), QStringLiteral("c")),
        },
        /*systemMode=*/false);
    QCOMPARE(names(r.apps), (QStringList{QStringLiteral("Apple"), QStringLiteral("banana"), QStringLiteral("cherry")}));
}

void TestAppModelAssembly::firstOccurrenceWinsFields()
{
    AppEntry first;
    first.name = QStringLiteral("Kate");
    first.storageId = QStringLiteral("kate");
    first.icon = QStringLiteral("kate-icon");
    AppEntry dup;
    dup.name = QStringLiteral("Kate (dup)");
    dup.storageId = QStringLiteral("kate");
    dup.icon = QStringLiteral("other-icon");

    const auto r = AppModelAssembly::assemble({first, dup}, false);
    QCOMPARE(r.apps.size(), 1);
    QCOMPARE(r.apps.first().name, QStringLiteral("Kate"));
    QCOMPARE(r.apps.first().icon, QStringLiteral("kate-icon"));
}

void TestAppModelAssembly::simpleModeDropsDuplicateWithoutMerging()
{
    // Simple mode: the first occurrence already carries the full category set,
    // so a repeat is dropped and its categories are NOT merged.
    const auto r = AppModelAssembly::assemble(
        {
            occ(QStringLiteral("Kate"), QStringLiteral("kate"), {QStringLiteral("Development")}),
            occ(QStringLiteral("Kate"), QStringLiteral("kate"), {QStringLiteral("Utilities")}),
        },
        false);
    QCOMPARE(r.apps.size(), 1);
    QCOMPARE(r.apps.first().categories, QStringList{QStringLiteral("Development")});
}

void TestAppModelAssembly::systemModeMergesCategoriesOfDuplicates()
{
    // System mode: an app reachable from several menu groups accumulates each
    // group's category onto the single entry.
    const auto r = AppModelAssembly::assemble(
        {
            occ(QStringLiteral("Kate"), QStringLiteral("kate"), {QStringLiteral("Development")}),
            occ(QStringLiteral("Kate"), QStringLiteral("kate"), {QStringLiteral("Utilities")}),
            occ(QStringLiteral("Kate"), QStringLiteral("kate"), {QStringLiteral("Development")}), // already present
        },
        /*systemMode=*/true);
    QCOMPARE(r.apps.size(), 1);
    QCOMPARE(r.apps.first().categories, (QStringList{QStringLiteral("Development"), QStringLiteral("Utilities")}));
}

void TestAppModelAssembly::collectsSortedUniqueCategories()
{
    const auto r = AppModelAssembly::assemble(
        {
            occ(QStringLiteral("A"), QStringLiteral("a"), {QStringLiteral("Internet"), QStringLiteral("Games")}),
            occ(QStringLiteral("B"), QStringLiteral("b"), {QStringLiteral("Games")}),
        },
        false);
    QCOMPARE(r.categories, (QStringList{QStringLiteral("Games"), QStringLiteral("Internet")}));
}

void TestAppModelAssembly::skipsEmptyStorageId()
{
    const auto r = AppModelAssembly::assemble(
        {
            occ(QStringLiteral("NoId"), QString()),
            occ(QStringLiteral("Real"), QStringLiteral("real")),
        },
        false);
    QCOMPARE(r.apps.size(), 1);
    QCOMPARE(r.apps.first().name, QStringLiteral("Real"));
}

void TestAppModelAssembly::emptyNameClaimsIdAndSuppressesLaterDuplicate()
{
    // An empty-name occurrence marks the id seen (mirrors the original walk),
    // so a later named occurrence of the same id is suppressed.
    const auto r = AppModelAssembly::assemble(
        {
            occ(QString(), QStringLiteral("ghost")),
            occ(QStringLiteral("Ghost"), QStringLiteral("ghost")),
        },
        false);
    QVERIFY(r.apps.isEmpty());
}

// System mode: the categories in the order the walk met them - the menu's
// own order (its <Layout>), not the alphabet (#223).
void TestAppModelAssembly::systemModeKeepsTheMenuOrder()
{
    const auto r = AppModelAssembly::assemble(
        {
            occ(QStringLiteral("A"), QStringLiteral("a"), {QStringLiteral("Zeta")}),
            occ(QStringLiteral("B"), QStringLiteral("b"), {QStringLiteral("Office")}),
            occ(QStringLiteral("C"), QStringLiteral("c"), {QStringLiteral("Alpha")}),
        },
        true);
    QCOMPARE(r.categories, (QStringList{QStringLiteral("Zeta"), QStringLiteral("Office"), QStringLiteral("Alpha")}));
}

// The flat buckets: locale-aware and case-insensitive, not by code point.
void TestAppModelAssembly::flatBucketsFollowTheLocale()
{
    QLocale::setDefault(QLocale(QLocale::German, QLocale::Germany));
    QStringList categories{QStringLiteral("Zubehör"), QStringLiteral("Ärzte"), QStringLiteral("büro"), QStringLiteral("Arbeit")};
    AppModelAssembly::sortForDisplay(categories);
    QCOMPARE(categories, (QStringList{QStringLiteral("Arbeit"), QStringLiteral("Ärzte"), QStringLiteral("büro"), QStringLiteral("Zubehör")}));
    QLocale::setDefault(QLocale::c());
}

void TestAppModelAssembly::orderLikeFollowsTheModelOrder()
{
    QStringList categories{QStringLiteral("Alpha"), QStringLiteral("Extra"), QStringLiteral("Zeta"), QStringLiteral("Office")};
    AppModelAssembly::orderLike(categories, {QStringLiteral("Zeta"), QStringLiteral("Office"), QStringLiteral("Alpha")});
    QCOMPARE(categories, (QStringList{QStringLiteral("Zeta"), QStringLiteral("Office"), QStringLiteral("Alpha"), QStringLiteral("Extra")}));
}

// Names sort the way Kicker and Dolphin sort them: "Qt Designer 9" before
// "Qt Designer 10". Two apps of one name (two web apps "Gmail") keep the
// menu's order instead of whatever the sort left (review 2026-12-15,
// A11-SO).
// Under the C locale too, as in CI: QCollator's numeric mode is not there.
void TestAppModelAssembly::sortsNumbersByValueAndTiesByTheMenu()
{
    const QLocale before;
    QLocale::setDefault(QLocale::c());
    const auto restore = qScopeGuard([&before] {
        QLocale::setDefault(before);
    });
    QVector<AppEntry> walk;
    walk << occ(QStringLiteral("Qt Designer 10"), QStringLiteral("d10")) << occ(QStringLiteral("Qt Designer 9"), QStringLiteral("d9"));
    for (int i = 0; i < 20; ++i) {
        walk << occ(QStringLiteral("Gmail"), QStringLiteral("gmail-%1").arg(i));
    }
    const auto apps = AppModelAssembly::assemble(walk, false).apps;
    QCOMPARE(apps.at(20).storageId, QStringLiteral("d9"));
    QCOMPARE(apps.at(21).storageId, QStringLiteral("d10"));
    for (int i = 0; i < 20; ++i) {
        QCOMPARE(apps.at(i).storageId, QStringLiteral("gmail-%1").arg(i));
    }
}

QTEST_GUILESS_MAIN(TestAppModelAssembly)
#include "test_appmodel_assembly.moc"
