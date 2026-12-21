/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    CategoryRows / CategoryRowsModel — the category sections' header,
    sub-header and item rows over a source app model, and the flat-index and
    category lookups the view navigates with.
*/

#include "menu/categoryrowsmodel.h"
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

// The storage ids of a row's apps: from its first flat index, as many as it
// has cells.
QStringList idsOf(const QModelIndex &row)
{
    const auto *model = qobject_cast<const CategoryRowsModel *>(row.model());
    const int first = row.data(CategoryRowsModel::FirstIndexRole).toInt();
    QStringList ids;
    for (int i = 0; i < row.data(CategoryRowsModel::CellsRole).toInt(); ++i) {
        ids.append(model->storageIdAt(first + i));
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
        QCOMPARE(idsOf(lastOfA), QStringList{QStringLiteral("a4")});

        const QModelIndex rowOfC = model.index(5, 0);
        QCOMPARE(rowOfC.data(CategoryRowsModel::SectionRole).toInt(), 1);
        QCOMPARE(idsOf(rowOfC), (QStringList{QStringLiteral("c0"), QStringLiteral("c1")}));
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
        QSignalSpy removed(&model, &QAbstractItemModel::rowsRemoved);
        model.setColumns(5);
        QCOMPARE(model.rowCount(), 4);
        // Rows removed, not a reset: a view keeps its place and its
        // delegates (a drag's cell among them).
        QCOMPARE(reset.count(), 0);
        QVERIFY(removed.count() >= 1);
        QCOMPARE(columns.count(), 1);
        QCOMPARE(sections.count(), 0); // same grouping, only new rows

        model.setColumns(5);
        QCOMPARE(removed.count(), 1);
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

        QCOMPARE(model.firstAppOfRow(0), -1); // the title of A
        QCOMPARE(model.firstAppOfRow(1), 0);
        QCOMPARE(model.firstAppOfRow(2), 2);
        QCOMPARE(model.firstAppOfRow(5), 5);
        QCOMPARE(model.firstAppOfRow(-1), -1);
        QCOMPARE(model.firstAppOfRow(99), -1);

        QCOMPARE(model.rowForCategory(QStringLiteral("A")), 0);
        QCOMPARE(model.rowForCategory(QStringLiteral("C")), 4);
        QCOMPARE(model.rowForCategory(QStringLiteral("missing")), -1);
        QCOMPARE(model.flatIndexOfCategory(QStringLiteral("C")), 5);
        QCOMPARE(model.flatIndexOfCategory(QStringLiteral("missing")), -1);
    }

    // A sub-header row per subfolder, named by the menu.
    void titledRowsNameTheirSubfolders()
    {
        StubAppModel source;
        source.setApps({
            app(QStringLiteral("own"), {QStringLiteral("Edu")}, {QStringLiteral("Edu/")}),
            app(QStringLiteral("math"), {QStringLiteral("Edu")}, {QStringLiteral("Edu/Math/")}),
        });
        CategoryRowsModel model;
        QAbstractItemModelTester tester(&model, QAbstractItemModelTester::FailureReportingMode::QtTest);
        model.setMenu({},
                      {{QStringLiteral("Edu/"), QStringLiteral("Bildung"), QString()},
                       {QStringLiteral("Edu/Math/"), QStringLiteral("Mathematik"), QStringLiteral("math-icon")}});
        model.setColumns(2);
        model.setSourceModel(&source);
        model.setActive(true);
        QCOMPARE(model.rowCount(), 4); // header, own, sub-header, math
        const QModelIndex subheader = model.index(2, 0);
        QVERIFY(subheader.data(CategoryRowsModel::IsSubheaderRole).toBool());
        QVERIFY(!subheader.data(CategoryRowsModel::IsHeaderRole).toBool());
        QCOMPARE(subheader.data(CategoryRowsModel::TitleRole).toString(), QStringLiteral("Mathematik"));
        QCOMPARE(subheader.data(CategoryRowsModel::FolderRole).toString(), QStringLiteral("Edu/Math/"));
        QCOMPARE(idsOf(model.index(3, 0)), QStringList{QStringLiteral("math")});
        QCOMPARE(model.storageIdAt(1), QStringLiteral("math"));
        // Where each is shown: the category's own apps in none, a
        // sub-section's in its folder (an app's menu edits start there).
        QCOMPARE(model.folderAt(0), QString());
        QCOMPARE(model.folderAt(1), QStringLiteral("Edu/Math/"));
        QCOMPARE(model.folderAt(2), QString());
        QCOMPARE(model.folderAt(-1), QString());
    }

    // A cell's app is a value with its fields, its id and its row in the
    // source - what the view shows and launches; out of range, an empty one.
    void appAtGivesTheCellsApp()
    {
        StubAppModel source;
        StubApp kate = app(QStringLiteral("kate"), {QStringLiteral("A")});
        kate.name = QStringLiteral("Kate");
        kate.icon = QStringLiteral("kate-icon");
        kate.comment = QStringLiteral("Edit text");
        kate.desktopFile = QStringLiteral("/x/kate.desktop");
        kate.installSource = QStringLiteral("Flatpak");
        source.setApps({app(QStringLiteral("other"), {QStringLiteral("B")}), kate});
        CategoryRowsModel model;
        model.setSourceModel(&source);
        model.setMenu({QStringLiteral("A"), QStringLiteral("B")}, {});
        model.setActive(true);
        const AppFields::Item item = model.appAt(0);
        QCOMPARE(item.storageId, QStringLiteral("kate"));
        QCOMPARE(item.name(), QStringLiteral("Kate"));
        QCOMPARE(item.iconName(), QStringLiteral("kate-icon"));
        QCOMPARE(item.comment(), QStringLiteral("Edit text"));
        QCOMPARE(item.desktopFile(), QStringLiteral("/x/kate.desktop"));
        QCOMPARE(item.installSource(), QStringLiteral("Flatpak"));
        QCOMPARE(item.proxyIndex, 1); // its row in the source
        QCOMPARE(model.appAt(2).proxyIndex, -1);
        QVERIFY(model.appAt(-1).storageId.isEmpty());
    }

    // The sections follow the menu's categories, in its order - not the
    // order the apps come in; each row knows its category.
    void theSectionsFollowTheMenusOrder()
    {
        StubAppModel source;
        source.setApps(sampleApps());
        CategoryRowsModel model;
        QAbstractItemModelTester tester(&model, QAbstractItemModelTester::FailureReportingMode::QtTest);
        model.setColumns(8);
        model.setSourceModel(&source);
        model.setActive(true);
        QCOMPARE(model.rowForCategory(QStringLiteral("A")), 0); // as first met
        model.setMenu({QStringLiteral("C"), QStringLiteral("A")}, {});
        QCOMPARE(model.rowForCategory(QStringLiteral("C")), 0);
        QCOMPARE(model.rowForCategory(QStringLiteral("A")), 2);
        QCOMPARE(model.categoryAt(1), QStringLiteral("C"));
        QCOMPARE(model.categoryAt(3), QStringLiteral("A"));
        QCOMPARE(model.categoryAt(4), QString());
    }

    // An app dragged along the sections: the rows follow it - within its
    // group it takes the place of the one it is over, into another group
    // where it is let go - without a reset; let go, what changed; the
    // source's changes wait for the end. The model contract holds all along.
    void anAppIsDraggedAlong()
    {
        StubAppModel source;
        source.setApps(sampleApps());
        CategoryRowsModel model;
        QAbstractItemModelTester tester(&model, QAbstractItemModelTester::FailureReportingMode::QtTest);
        model.setSourceModel(&source);
        model.setColumns(3);
        model.setActive(true);
        // A: a0 a1 a2 / a3 a4; C: c0 c1 - rows 0 (A), 1, 2, 3 (C), 4.
        QCOMPARE(model.rowCount(), 5);
        QSignalSpy reset(&model, &QAbstractItemModel::modelReset);
        QSignalSpy sections(&model, &CategoryRowsModel::sectionsChanged);
        QSignalSpy revision(&model, &CategoryRowsModel::revisionChanged);
        QVERIFY(model.beginDrag(1));
        QVERIFY(model.isDragging());
        QVERIFY(!model.beginDrag(2));
        model.dragTo(2, 1); // over a4
        QCOMPARE(model.dragIndex(), 4);
        QCOMPARE(idsOf(model.index(1, 0)), (QStringList{QStringLiteral("a0"), QStringLiteral("a2"), QStringLiteral("a3")}));
        QCOMPARE(idsOf(model.index(2, 0)), (QStringList{QStringLiteral("a4"), QStringLiteral("a1")}));
        QVERIFY(revision.count() >= 1);
        // Past the end of its row, last already: nothing laid out anew (a
        // pointer moving there would re-read every cell at every step).
        const auto laidOut = revision.count();
        model.dragTo(2, 5);
        QCOMPARE(model.dragIndex(), 4);
        QCOMPARE(revision.count(), laidOut);
        // The source changes meanwhile: it waits.
        QVector<StubApp> more = sampleApps();
        more.append(app(QStringLiteral("c2"), {QStringLiteral("C")}));
        source.setApps(more);
        QCoreApplication::processEvents();
        QCOMPARE(model.itemCount(), 7);
        model.dragTo(4, 0); // C, first
        QCOMPARE(model.dragIndex(), 4);
        QCOMPARE(idsOf(model.index(4, 0)), (QStringList{QStringLiteral("a1"), QStringLiteral("c0"), QStringLiteral("c1")}));
        QCOMPARE(reset.count(), 0);
        QCOMPARE(sections.count(), 0);
        const QVariantMap done = model.dragResult();
        QVERIFY(model.isDragging());
        model.commitDrag();
        QVERIFY(!model.isDragging());
        QCOMPARE(done.value(QStringLiteral("storageId")).toString(), QStringLiteral("a1"));
        QCOMPARE(done.value(QStringLiteral("fromCategory")).toString(), QStringLiteral("A"));
        QCOMPARE(done.value(QStringLiteral("toCategory")).toString(), QStringLiteral("C"));
        QCOMPARE(done.value(QStringLiteral("order")).toStringList(), (QStringList{QStringLiteral("a1"), QStringLiteral("c0"), QStringLiteral("c1")}));
        QVERIFY(done.value(QStringLiteral("moved")).toBool());
        QVERIFY(model.dragResult().isEmpty());
        // Then the source's: c2 there.
        QTRY_COMPARE(model.itemCount(), 8);
    }

    // Cancelled, or let go where it began: as it was.
    void aDragIsCancelled()
    {
        StubAppModel source;
        source.setApps(sampleApps());
        CategoryRowsModel model;
        QAbstractItemModelTester tester(&model, QAbstractItemModelTester::FailureReportingMode::QtTest);
        model.setSourceModel(&source);
        model.setColumns(3);
        model.setActive(true);
        QVERIFY(model.beginDrag(0));
        model.dragTo(4, 1);
        model.cancelDrag();
        QVERIFY(!model.isDragging());
        QCOMPARE(idsOf(model.index(1, 0)), (QStringList{QStringLiteral("a0"), QStringLiteral("a1"), QStringLiteral("a2")}));
        QVERIFY(model.beginDrag(0));
        model.dragTo(1, 0);
        QVERIFY(!model.dragResult().value(QStringLiteral("moved")).toBool());
        model.commitDrag();
    }
};

QTEST_GUILESS_MAIN(TestCategoryRows)
#include "test_categoryrows.moc"
