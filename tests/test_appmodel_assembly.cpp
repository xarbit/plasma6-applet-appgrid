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

#include "apps/appmodelassembly.h"
#include "menu/menuscanner.h"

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
    void firstOccurrenceWinsFields();
    void mergesCategoriesOfDuplicates();
    void mergesTheFoldersOfDuplicates();
    void keepsEachAppsMenuPosition();
    void sortsNumbersByValueAndTiesByTheMenu();
    void collectsCategoriesInMenuOrder();
    void skipsEmptyStorageId();
    void emptyNameClaimsIdAndSuppressesLaterDuplicate();
};

void TestAppModelAssembly::sortsCaseInsensitiveByName()
{
    const auto r = AppModelAssembly::assemble({
        occ(QStringLiteral("banana"), QStringLiteral("b")),
        occ(QStringLiteral("Apple"), QStringLiteral("a")),
        occ(QStringLiteral("cherry"), QStringLiteral("c")),
    });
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

    const auto r = AppModelAssembly::assemble({first, dup});
    QCOMPARE(r.apps.size(), 1);
    QCOMPARE(r.apps.first().name, QStringLiteral("Kate"));
    QCOMPARE(r.apps.first().icon, QStringLiteral("kate-icon"));
}

void TestAppModelAssembly::mergesCategoriesOfDuplicates()
{
    // An app reachable from several menu groups accumulates each group's
    // category onto the single entry.
    const auto r = AppModelAssembly::assemble({
        occ(QStringLiteral("Kate"), QStringLiteral("kate"), {QStringLiteral("Development")}),
        occ(QStringLiteral("Kate"), QStringLiteral("kate"), {QStringLiteral("Utilities")}),
        occ(QStringLiteral("Kate"), QStringLiteral("kate"), {QStringLiteral("Development")}), // already present
    });
    QCOMPARE(r.apps.size(), 1);
    QCOMPARE(r.apps.first().categories, (QStringList{QStringLiteral("Development"), QStringLiteral("Utilities")}));
}

// Every menu folder an app sits in, in the menu's order, once each: each of
// its categories knows its subfolder from them (the sections' sub-headers).
void TestAppModelAssembly::mergesTheFoldersOfDuplicates()
{
    const auto placed = [](const QString &folder) {
        AppEntry e = occ(QStringLiteral("Kate"), QStringLiteral("kate"), {MenuScanner::categoryOf(folder)});
        e.folders = {folder};
        return e;
    };
    const auto r = AppModelAssembly::assemble({
        placed(QStringLiteral("Development/Editors/")),
        placed(QStringLiteral("Utilities/")),
        placed(QStringLiteral("Development/Editors/")), // already present
    });
    QCOMPARE(r.apps.size(), 1);
    QCOMPARE(r.apps.first().folders, (QStringList{QStringLiteral("Development/Editors/"), QStringLiteral("Utilities/")}));
}

// The apps come out sorted by name, each keeping where the menu listed it in
// each of its folders, so the category sections can follow the menu editor
// (#223; per folder: review 2026-12-15, A1-SO).
void TestAppModelAssembly::keepsEachAppsMenuPosition()
{
    const auto in = [](const QString &name, const QString &folder) {
        AppEntry e = occ(name, name.toLower(), {MenuScanner::categoryOf(folder)});
        e.folders = {folder};
        return e;
    };
    const QVector<AppEntry> walk{
        in(QStringLiteral("Zeta"), QStringLiteral("Games/")),
        in(QStringLiteral("Alpha"), QStringLiteral("Games/")),
        in(QStringLiteral("Zeta"), QStringLiteral("Office/")),
    };
    const auto result = AppModelAssembly::assemble(walk);
    QCOMPARE(names(result.apps), (QStringList{QStringLiteral("Alpha"), QStringLiteral("Zeta")}));
    QCOMPARE(result.apps.at(0).menuPositions, QList<int>{1});
    QCOMPARE(result.apps.at(1).menuPositions, (QList<int>{0, 2}));
}

void TestAppModelAssembly::collectsCategoriesInMenuOrder()
{
    const auto r = AppModelAssembly::assemble({
        occ(QStringLiteral("A"), QStringLiteral("a"), {QStringLiteral("Internet"), QStringLiteral("Games")}),
        occ(QStringLiteral("B"), QStringLiteral("b"), {QStringLiteral("Games")}),
    });
    // The menu's order, as first met - not sorted (the menu editor's order).
    QCOMPARE(r.categories, (QStringList{QStringLiteral("Internet"), QStringLiteral("Games")}));
}

void TestAppModelAssembly::skipsEmptyStorageId()
{
    const auto r = AppModelAssembly::assemble({
        occ(QStringLiteral("NoId"), QString()),
        occ(QStringLiteral("Real"), QStringLiteral("real")),
    });
    QCOMPARE(r.apps.size(), 1);
    QCOMPARE(r.apps.first().name, QStringLiteral("Real"));
}

void TestAppModelAssembly::emptyNameClaimsIdAndSuppressesLaterDuplicate()
{
    // An empty-name occurrence marks the id seen (mirrors the original walk),
    // so a later named occurrence of the same id is suppressed.
    const auto r = AppModelAssembly::assemble({
        occ(QString(), QStringLiteral("ghost")),
        occ(QStringLiteral("Ghost"), QStringLiteral("ghost")),
    });
    QVERIFY(r.apps.isEmpty());
}

// Names sort the way Kicker and Dolphin sort them: "Qt Designer 9" before
// "Qt Designer 10". Two apps of one name (two web apps "Gmail") keep the
// menu's order instead of whatever the sort left - an unstable sort could
// swap them when an unrelated app came (review 2026-12-15, A11-SO). Under
// the C locale too, as in CI: QCollator's numeric mode is not there.
void TestAppModelAssembly::sortsNumbersByValueAndTiesByTheMenu()
{
    const QLocale before;
    QLocale::setDefault(QLocale::c());
    const auto restore = qScopeGuard([&before] {
        QLocale::setDefault(before);
    });
    const auto in = [](const QString &name, const QString &id) {
        AppEntry e = occ(name, id, {QStringLiteral("Internet")});
        e.folders = {QStringLiteral("Internet/")};
        return e;
    };
    QVector<AppEntry> walk;
    walk << in(QStringLiteral("Qt Designer 10"), QStringLiteral("d10")) << in(QStringLiteral("Qt Designer 9"), QStringLiteral("d9"));
    for (int i = 0; i < 20; ++i) {
        walk << in(QStringLiteral("Gmail"), QStringLiteral("gmail-%1").arg(i));
    }
    const auto apps = AppModelAssembly::assemble(walk).apps;
    QCOMPARE(apps.at(20).storageId, QStringLiteral("d9"));
    QCOMPARE(apps.at(21).storageId, QStringLiteral("d10"));
    for (int i = 0; i < 20; ++i) {
        QCOMPARE(apps.at(i).storageId, QStringLiteral("gmail-%1").arg(i));
    }
}

QTEST_GUILESS_MAIN(TestAppModelAssembly)
#include "test_appmodel_assembly.moc"
