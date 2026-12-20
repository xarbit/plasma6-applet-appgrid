/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Unit tests for CategoryQueries: the pure category grouping extracted from
    AppFilterModel, exercised against a stub source model.
*/

#include <QTest>

#include "menu/categoryqueries.h"
#include "stubappmodel.h"

class TestCategoryQueries : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    void appDataMapExposesSharedFields();
    void nonEmptyCategoriesSkipHiddenApps();
    void theMenusOrderHolds();
    void nonEmptyCategoriesSkipAppsOutsideTheMenu();
};

void TestCategoryQueries::appDataMapExposesSharedFields()
{
    StubAppModel model;
    model.setApps({
        {QStringLiteral("Kate"),
         QStringLiteral("kate-icon"),
         QStringLiteral("/x/kate.desktop"),
         {QStringLiteral("Development")},
         QStringLiteral("Editor"),
         QStringLiteral("kate"),
         {},
         QStringLiteral("Text editor"),
         QStringLiteral("System")},
    });
    const QVariantMap map = CategoryQueries::appDataMap(model.index(0, 0));
    QCOMPARE(map.value(QStringLiteral("name")).toString(), QStringLiteral("Kate"));
    QCOMPARE(map.value(QStringLiteral("iconName")).toString(), QStringLiteral("kate-icon"));
    QCOMPARE(map.value(QStringLiteral("desktopFile")).toString(), QStringLiteral("/x/kate.desktop"));
    QCOMPARE(map.value(QStringLiteral("storageId")).toString(), QStringLiteral("kate"));
    QCOMPARE(map.value(QStringLiteral("comment")).toString(), QStringLiteral("Text editor"));
    QCOMPARE(map.value(QStringLiteral("installSource")).toString(), QStringLiteral("System"));
    // One vocabulary (AppFields): the generic name is part of it, no
    // caller's extra (review 2026-12-14 second round, R1-A).
    QCOMPARE(map.value(QStringLiteral("genericName")).toString(), QStringLiteral("Editor"));
}

void TestCategoryQueries::nonEmptyCategoriesSkipHiddenApps()
{
    StubAppModel model;
    model.setApps({
        {QStringLiteral("A"), {}, {}, {QStringLiteral("X"), QStringLiteral("Y")}, {}, QStringLiteral("a"), {}, {}, {}},
        {QStringLiteral("B"), {}, {}, {QStringLiteral("Z")}, {}, QStringLiteral("b"), {}, {}, {}},
    });
    QStringList categories = CategoryQueries::nonEmptyCategories(&model, {}, [](const QString &sid) {
        return sid == QLatin1String("b");
    });
    categories.sort();
    QCOMPARE(categories, QStringList({QStringLiteral("X"), QStringLiteral("Y")}));
    QVERIFY(CategoryQueries::nonEmptyCategories(nullptr, {}, [](const QString &) {
                return false;
            }).isEmpty());
}

// A favourite the menu does not list (#224) stays out of the grid, so its
// bucket must not offer a category tab whose grid is empty.
void TestCategoryQueries::nonEmptyCategoriesSkipAppsOutsideTheMenu()
{
    StubAppModel model;
    model.setApps({
        {QStringLiteral("Kate"), {}, {}, {QStringLiteral("Dev")}, {}, QStringLiteral("kate"), {}, {}, {}},
        {QStringLiteral("Web App"), {}, {}, {QStringLiteral("Other")}, {}, QStringLiteral("webapp"), {}, {}, {}, true},
    });
    const QStringList categories = CategoryQueries::nonEmptyCategories(&model, {}, [](const QString &) {
        return false;
    });
    QCOMPARE(categories, QStringList({QStringLiteral("Dev")}));
}

// The categories come in the menu's order (the model's list), only those
// with an app; with no list, as first met - never re-sorted.
void TestCategoryQueries::theMenusOrderHolds()
{
    StubAppModel model;
    model.setApps({
        {QStringLiteral("A"), {}, {}, {QStringLiteral("Alpha")}, {}, QStringLiteral("a"), {}, {}, {}},
        {QStringLiteral("Z"), {}, {}, {QStringLiteral("Zeta")}, {}, QStringLiteral("z"), {}, {}, {}},
    });
    const QStringList order{QStringLiteral("Zeta"), QStringLiteral("Empty"), QStringLiteral("Alpha")};
    const auto none = [](const QString &) {
        return false;
    };
    QCOMPARE(CategoryQueries::nonEmptyCategories(&model, order, none), (QStringList{QStringLiteral("Zeta"), QStringLiteral("Alpha")}));
    QCOMPARE(CategoryQueries::nonEmptyCategories(&model, {}, none), (QStringList{QStringLiteral("Alpha"), QStringLiteral("Zeta")}));
}

QTEST_GUILESS_MAIN(TestCategoryQueries)
#include "test_categoryqueries.moc"
