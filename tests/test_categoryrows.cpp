/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    CategoryRows / CategoryRowsModel — the By Category view's header,
    sub-header and item rows over a source app model, and the flat-index and
    category lookups the view navigates with.
*/

#include "appfiltermodel.h"
#include "categorylayout.h"
#include "categoryrowsmodel.h"
#include "stubappmodel.h"

#include <QAbstractItemModelTester>
#include <QSignalSpy>
#include <QTest>
#include <QVariantMap>

using CategoryRows::GroupShape;
using CategoryRows::Kind;
using CategoryRows::Row;

namespace
{
StubApp app(const QString &id, const QStringList &categories, const QStringList &folders = {})
{
    StubApp stub{id, {}, {}, categories, {}, id, {}, {}, {}};
    stub.folders = folders;
    return stub;
}

// Sections of untitled groups of these sizes, as the flat layout gives them.
QList<QList<GroupShape>> flat(const QList<int> &sizes)
{
    QList<QList<GroupShape>> sections;
    for (const int size : sizes) {
        sections.append(size > 0 ? QList<GroupShape>{GroupShape{size, false}} : QList<GroupShape>{});
    }
    return sections;
}

// Category "A" holds a0..a4, "C" holds c0 and c1.
QVector<StubApp> sampleApps()
{
    QVector<StubApp> apps;
    for (int i = 0; i < 5; ++i) {
        apps.append(app(QStringLiteral("a%1").arg(i), {QStringLiteral("A")}));
    }
    apps.append(app(QStringLiteral("c0"), {QStringLiteral("C")}));
    apps.append(app(QStringLiteral("c1"), {QStringLiteral("C")}));
    return apps;
}

QStringList idsOf(const QVariantList &apps)
{
    QStringList ids;
    for (const QVariant &entry : apps) {
        ids.append(entry.toMap().value(QStringLiteral("storageId")).toString());
    }
    return ids;
}
}

class TestCategoryRows : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    // Up/Down by rows: each section starts a new row. Sections of 2, 2 and
    // 8 apps in 6 columns:  A: 0 1 | B: 2 3 | C: 4 5 6 7 8 9 / 10 11
    void verticalTargetFollowsTheRows_data()
    {
        QTest::addColumn<int>("from");
        QTest::addColumn<bool>("down");
        QTest::addColumn<int>("to");
        QTest::newRow("down A0 -> B0") << 0 << true << 2;
        QTest::newRow("down B0 -> C0") << 2 << true << 4;
        QTest::newRow("down C0 -> C6") << 4 << true << 10;
        QTest::newRow("down C3 -> last of short row") << 7 << true << 11;
        QTest::newRow("down last row stays") << 11 << true << 11;
        QTest::newRow("up B1 -> A1") << 3 << false << 1;
        QTest::newRow("up C1 -> B1") << 5 << false << 3;
        QTest::newRow("up C7 -> C1") << 11 << false << 5;
        QTest::newRow("up A1 leaves the grid") << 1 << false << -1;
        QTest::newRow("up C5 -> last of B") << 9 << false << 3;
    }
    void verticalTargetFollowsTheRows()
    {
        QFETCH(int, from);
        QFETCH(bool, down);
        QFETCH(int, to);
        QCOMPARE(CategoryRows::verticalTarget(CategoryRows::build(flat({2, 2, 8}), 6), from, down), to);
    }

    void buildSplitsSectionsIntoRows()
    {
        const QList<Row> rows = CategoryRows::build(flat({5, 0, 2}), 2);
        const QList<Row> expected{
            {Kind::Header, 0, 0, 0, 0, 0},
            {Kind::Items, 0, 0, 0, 2, 0},
            {Kind::Items, 0, 0, 2, 2, 2},
            {Kind::Items, 0, 0, 4, 1, 4},
            {Kind::Header, 1, 0, 0, 0, 5},
            {Kind::Header, 2, 0, 0, 0, 5},
            {Kind::Items, 2, 0, 0, 2, 5},
        };
        QCOMPARE(rows, expected);
    }

    // A titled group (a subfolder) gets its sub-header row; the untitled one
    // (the category's own apps) none. Groups count on in one flat index.
    void buildGivesTitledGroupsASubheader()
    {
        const QList<Row> rows = CategoryRows::build({{GroupShape{1, false}, GroupShape{3, true}}}, 2);
        const QList<Row> expected{
            {Kind::Header, 0, 0, 0, 0, 0},
            {Kind::Items, 0, 0, 0, 1, 0},
            {Kind::Subheader, 0, 1, 0, 0, 1},
            {Kind::Items, 0, 1, 0, 2, 1},
            {Kind::Items, 0, 1, 2, 1, 3},
        };
        QCOMPARE(rows, expected);
    }

    // Up/Down pass a sub-header as they pass a header.
    void verticalTargetSkipsSubheaders()
    {
        const QList<Row> rows = CategoryRows::build({{GroupShape{1, false}, GroupShape{3, true}}}, 2);
        QCOMPARE(CategoryRows::verticalTarget(rows, 0, true), 1);
        QCOMPARE(CategoryRows::verticalTarget(rows, 2, false), 0);
    }

    void buildClampsColumns()
    {
        QCOMPARE(CategoryRows::build(flat({2}), 0), CategoryRows::build(flat({2}), 1));
        QCOMPARE(CategoryRows::build(flat({2}), 1).size(), 3);
        QVERIFY(CategoryRows::build({}, 4).isEmpty());
    }

    void inactiveModelIsEmpty()
    {
        StubAppModel source;
        source.setApps(sampleApps());
        CategoryRowsModel model;
        // The model contract, checked on every change (review 2026-12-13, A9-DS).
        QAbstractItemModelTester tester(&model, QAbstractItemModelTester::FailureReportingMode::QtTest);
        model.setSourceModel(&source);
        QCOMPARE(model.rowCount(), 0);
        QCOMPARE(model.itemCount(), 0);

        model.setActive(true);
        QCOMPARE(model.rowCount(), 2 + 5 + 2); // grouped at once, not a turn later
        model.setActive(false);
        QCOMPARE(model.rowCount(), 0);
    }

    // A source change that leaves the grouping as it was resets nothing
    // (review 2026-12-14, A6-MI).
    void anUnchangedGroupingDoesNotReset()
    {
        StubAppModel source;
        source.setApps(sampleApps());
        CategoryRowsModel model;
        model.setSourceModel(&source);
        model.setActive(true);
        QSignalSpy resets(&model, &QAbstractItemModel::modelReset);
        Q_EMIT source.dataChanged(source.index(0, 0), source.index(0, 0));
        QTest::qWait(50);
        QCOMPARE(resets.count(), 0);
    }

    void modelExposesRows()
    {
        StubAppModel source;
        source.setApps(sampleApps());
        CategoryRowsModel model;
        // The model contract, checked on every change (review 2026-12-13, A9-DS).
        QAbstractItemModelTester tester(&model, QAbstractItemModelTester::FailureReportingMode::QtTest);
        model.setColumns(2);
        model.setSourceModel(&source);
        model.setActive(true);
        QCOMPARE(model.rowCount(), 6); // A: header + 3 rows, C: header + 1 row

        const QModelIndex header = model.index(0, 0);
        QVERIFY(header.data(CategoryRowsModel::IsHeaderRole).toBool());
        QCOMPARE(header.data(CategoryRowsModel::CategoryRole).toString(), QStringLiteral("A"));

        const QModelIndex lastOfA = model.index(3, 0);
        QVERIFY(!lastOfA.data(CategoryRowsModel::IsHeaderRole).toBool());
        QCOMPARE(lastOfA.data(CategoryRowsModel::FirstIndexRole).toInt(), 4);
        QCOMPARE(idsOf(lastOfA.data(CategoryRowsModel::ItemsRole).toList()), QStringList{QStringLiteral("a4")});

        const QModelIndex rowOfC = model.index(5, 0);
        QCOMPARE(rowOfC.data(CategoryRowsModel::SectionRole).toInt(), 1);
        QCOMPARE(idsOf(rowOfC.data(CategoryRowsModel::ItemsRole).toList()), (QStringList{QStringLiteral("c0"), QStringLiteral("c1")}));
    }

    void columnsChangeRelayouts()
    {
        StubAppModel source;
        source.setApps(sampleApps());
        CategoryRowsModel model;
        // The model contract, checked on every change (review 2026-12-13, A9-DS).
        QAbstractItemModelTester tester(&model, QAbstractItemModelTester::FailureReportingMode::QtTest);
        model.setSourceModel(&source);
        model.setActive(true);
        QCOMPARE(model.rowCount(), 9);

        QSignalSpy reset(&model, &QAbstractItemModel::modelReset);
        QSignalSpy columns(&model, &CategoryRowsModel::columnsChanged);
        QSignalSpy sections(&model, &CategoryRowsModel::sectionsChanged);
        model.setColumns(5);
        QCOMPARE(model.rowCount(), 4);
        QCOMPARE(reset.count(), 1);
        QCOMPARE(columns.count(), 1);
        QCOMPARE(sections.count(), 0); // same grouping, only new rows

        model.setColumns(5);
        QCOMPARE(reset.count(), 1);
    }

    void sourceChangeRegroupsOnce()
    {
        StubAppModel source;
        source.setApps(sampleApps());
        CategoryRowsModel model;
        // The model contract, checked on every change (review 2026-12-13, A9-DS).
        QAbstractItemModelTester tester(&model, QAbstractItemModelTester::FailureReportingMode::QtTest);
        model.setSourceModel(&source);
        model.setActive(true);

        QSignalSpy sections(&model, &CategoryRowsModel::sectionsChanged);
        source.setApps({app(QStringLiteral("b0"), {QStringLiteral("B")})});
        source.setApps({app(QStringLiteral("b0"), {QStringLiteral("B")}), app(QStringLiteral("b1"), {QStringLiteral("B")})});
        QCOMPARE(sections.count(), 0); // coalesced to the next turn
        QTRY_COMPARE(sections.count(), 1);
        QCOMPARE(model.itemCount(), 2);
        QCOMPARE(model.storageIdAt(1), QStringLiteral("b1"));
    }

    void lookups()
    {
        StubAppModel source;
        source.setApps(sampleApps());
        CategoryRowsModel model;
        // The model contract, checked on every change (review 2026-12-13, A9-DS).
        QAbstractItemModelTester tester(&model, QAbstractItemModelTester::FailureReportingMode::QtTest);
        model.setColumns(2);
        model.setSourceModel(&source);
        model.setActive(true);

        QCOMPARE(model.itemCount(), 7);
        QCOMPARE(model.storageIdAt(0), QStringLiteral("a0"));
        QCOMPARE(model.storageIdAt(5), QStringLiteral("c0"));
        QCOMPARE(model.storageIdAt(7), QString());
        QCOMPARE(model.proxyIndexAt(6), 6);
        QCOMPARE(model.proxyIndexAt(-1), -1);

        QCOMPARE(model.rowForFlatIndex(0), 1);
        QCOMPARE(model.rowForFlatIndex(3), 2);
        QCOMPARE(model.rowForFlatIndex(4), 3);
        QCOMPARE(model.rowForFlatIndex(6), 5);
        QCOMPARE(model.rowForFlatIndex(7), -1);

        QCOMPARE(model.rowForCategory(QStringLiteral("A")), 0);
        QCOMPARE(model.rowForCategory(QStringLiteral("C")), 4);
        QCOMPARE(model.rowForCategory(QStringLiteral("missing")), -1);
        QCOMPARE(model.flatIndexOfCategory(QStringLiteral("C")), 5);
        QCOMPARE(model.flatIndexOfCategory(QStringLiteral("missing")), -1);
    }

    // With titles: a sub-header row per subfolder, named by the menu.
    void titledRowsNameTheirSubfolders()
    {
        StubAppModel source;
        source.setApps({
            app(QStringLiteral("own"), {QStringLiteral("Edu")}, {QStringLiteral("Edu/")}),
            app(QStringLiteral("math"), {QStringLiteral("Edu")}, {QStringLiteral("Edu/Math/")}),
        });
        CategoryRowsModel model;
        QAbstractItemModelTester tester(&model, QAbstractItemModelTester::FailureReportingMode::QtTest);
        model.setMenuFolders({{QStringLiteral("Edu/"), QStringLiteral("Bildung"), QString()},
                              {QStringLiteral("Edu/Math/"), QStringLiteral("Mathematik"), QStringLiteral("math-icon")}});
        model.setSubfolders(int(CategoryLayout::Subfolders::Titled));
        model.setColumns(2);
        model.setSourceModel(&source);
        model.setActive(true);
        QCOMPARE(model.rowCount(), 4); // header, own, sub-header, math
        const QModelIndex subheader = model.index(2, 0);
        QVERIFY(subheader.data(CategoryRowsModel::IsSubheaderRole).toBool());
        QVERIFY(!subheader.data(CategoryRowsModel::IsHeaderRole).toBool());
        QCOMPARE(subheader.data(CategoryRowsModel::TitleRole).toString(), QStringLiteral("Mathematik"));
        QCOMPARE(subheader.data(CategoryRowsModel::FolderRole).toString(), QStringLiteral("Edu/Math/"));
        QCOMPARE(idsOf(model.index(3, 0).data(CategoryRowsModel::ItemsRole).toList()), QStringList{QStringLiteral("math")});
        QCOMPARE(model.storageIdAt(1), QStringLiteral("math"));

        // Back to flat: one group, no sub-header: header and one row of two.
        model.setSubfolders(int(CategoryLayout::Subfolders::Flat));
        QCOMPARE(model.rowCount(), 2);
    }

    // As folders: a tile per subfolder - its path, name, icon, how many apps
    // and the first four's icons - that launches nothing.
    void folderTilesCarryWhatTheyShow()
    {
        StubAppModel source;
        QVector<StubApp> apps{app(QStringLiteral("own"), {QStringLiteral("Edu")}, {QStringLiteral("Edu/")})};
        for (int i = 0; i < 5; ++i) {
            StubApp member = app(QStringLiteral("m%1").arg(i), {QStringLiteral("Edu")}, {QStringLiteral("Edu/Math/")});
            member.icon = QStringLiteral("icon%1").arg(i);
            apps.append(member);
        }
        source.setApps(apps);
        CategoryRowsModel model;
        model.setMenuFolders({{QStringLiteral("Edu/Math/"), QStringLiteral("Mathematik"), QStringLiteral("math-icon")}});
        model.setSubfolders(int(CategoryLayout::Subfolders::Folders));
        model.setColumns(6);
        model.setSourceModel(&source);
        model.setActive(true);
        QCOMPARE(model.itemCount(), 2); // own, the tile
        const QVariantMap tile = model.index(1, 0).data(CategoryRowsModel::ItemsRole).toList().at(1).toMap();
        QVERIFY(tile.value(QStringLiteral("isFolder")).toBool());
        QCOMPARE(tile.value(QStringLiteral("folder")).toString(), QStringLiteral("Edu/Math/"));
        QCOMPARE(tile.value(QStringLiteral("name")).toString(), QStringLiteral("Mathematik"));
        QCOMPARE(tile.value(QStringLiteral("iconName")).toString(), QStringLiteral("math-icon"));
        QCOMPARE(tile.value(QStringLiteral("count")).toInt(), 5);
        QCOMPARE(tile.value(QStringLiteral("preview")).toStringList(),
                 (QStringList{QStringLiteral("icon0"), QStringLiteral("icon1"), QStringLiteral("icon2"), QStringLiteral("icon3")}));
        QCOMPARE(model.folderAt(1), QStringLiteral("Edu/Math/"));
        QCOMPARE(model.folderAt(0), QString());
        QCOMPARE(model.proxyIndexAt(1), -1);
        QCOMPARE(model.storageIdAt(1), QString());
    }

    // A category tab shows that category alone: the sections follow the
    // filter model's category.
    void aCategoryTabShowsItsCategoryAlone()
    {
        // "ac" is in both: filtered on C, it must not bring A's section along.
        StubAppModel source;
        QVector<StubApp> apps = sampleApps();
        apps.append(app(QStringLiteral("ac"), {QStringLiteral("A"), QStringLiteral("C")}));
        source.setApps(apps);
        AppFilterModel filter;
        filter.setSourceModel(&source);
        CategoryRowsModel model;
        model.setSourceModel(&filter);
        model.setActive(true);
        QCOMPARE(model.itemCount(), 6 + 3);
        filter.setFilterCategory(QStringLiteral("C"));
        QTRY_COMPARE(model.itemCount(), 3);
        QCOMPARE(model.rowForCategory(QStringLiteral("A")), -1);
        QCOMPARE(model.rowForCategory(QStringLiteral("C")), 0);
    }
};

QTEST_GUILESS_MAIN(TestCategoryRows)
#include "test_categoryrows.moc"
