/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Tests for UnifiedSearchModel: row concatenation across the app
    proxy and the runner proxy, role mapping for each side, and the
    derived rows (ResultType, IsSectionBoundary, ShortcutNumber,
    SourceIndex).
*/

#include <QAbstractItemModelTester>
#include <QFile>
#include <QScopeGuard>
#include <QSignalSpy>
#include <QStandardItemModel>
#include <QStringListModel>
#include <QTemporaryDir>
#include <QTest>

#include <KRunner/Action>
#include <KRunner/ResultsModel>

#include "apps/appfiltermodel.h"
#include "apps/appmodel.h"
#include "search/runnerfiltermodel.h"
#include "search/searchselection.h"
#include "search/unifiedsearchmodel.h"
#include "stubappmodel.h"

// KRunner-shaped source exposing an "actions" role: a QVariantList of
// QVariant-wrapped KRunner::Action, exactly as ResultsModel hands them over.
// QStringListModel can't carry this role, so without it the unwrap loop in
// UnifiedSearchModel::runnerActions never runs.
class RunnerActionsStubModel : public QAbstractListModel
{
public:
    static constexpr int ActionsRole = Qt::UserRole + 1;
    struct Row {
        QString display;
        QVariantList actions;
    };

    void setRows(const QVector<Row> &rows)
    {
        beginResetModel();
        m_rows = rows;
        endResetModel();
    }

    int rowCount(const QModelIndex & = {}) const override
    {
        return static_cast<int>(m_rows.size());
    }

    QVariant data(const QModelIndex &idx, int role) const override
    {
        if (!idx.isValid() || idx.row() >= m_rows.size()) {
            return {};
        }
        const auto &r = m_rows.at(idx.row());
        if (role == Qt::DisplayRole) {
            return r.display;
        }
        if (role == ActionsRole) {
            return r.actions;
        }
        return {};
    }

    QHash<int, QByteArray> roleNames() const override
    {
        return {{Qt::DisplayRole, QByteArrayLiteral("display")}, {ActionsRole, QByteArrayLiteral("actions")}};
    }

private:
    QVector<Row> m_rows;
};

class TestUnifiedSearch : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void init();
    void emptyHasZeroRowCount();
    void appOnlyMaps1to1();
    void aResultReadRightAfterASearchIsTheNewOne();
    void appDescribedByGenericNameOptIn();
    void runnerOnlyMapsToDisplayRole();
    void appBeforeRunnerInRowOrder();
    void shortcutNumberCapsAtNine();
    void sourceIndexRelativeToEachSide();
    void resultTypeReflectsRowSide();
    void getReturnsAllRolesForRow();
    void resultKeyNamesTheResult();
    void sectionsAreLabelledByTheModel();
    void favouritesFoundHaveTheirOwnSection();
    void dataReturnsEmptyForInvalidIndex();
    void roleNamesContainsAllPublicRoles();
    void krunnersRolesReachTheRow();
    void runnerActionsEmptyForAppRow();
    void runnerActionsEmptyForOutOfRangeRow();
    void runnerActionsUnwrapsAndSkipsEmpty();
    void rowsAreUpdatedInPlace();
    void inPlaceRunnerUpdateIsAnnounced();
    void aRunnerIconIsNeverAUrl();

private:
    // Source changes reach the unified model as one queued reset; run it.
    static void settle()
    {
        QCoreApplication::processEvents();
    }

    StubAppModel m_appSource;
    AppFilterModel m_appFilter;
    QStringListModel m_runnerSource;
    RunnerFilterModel m_runnerFilter;
    UnifiedSearchModel m_unified;
};

void TestUnifiedSearch::init()
{
    m_appSource.setApps({});
    m_appFilter.setSourceModel(&m_appSource);
    m_runnerSource.setStringList({});
    m_runnerFilter.setSourceModel(&m_runnerSource);
    m_runnerFilter.setAppModel(&m_appFilter);
    m_unified.setAppModel(&m_appFilter);
    m_unified.setRunnerModel(&m_runnerFilter);
}

void TestUnifiedSearch::emptyHasZeroRowCount()
{
    QCOMPARE(m_unified.rowCount(), 0);
    QCOMPARE(m_unified.appResultCount(), 0);
    QCOMPARE(m_unified.runnerResultCount(), 0);
}

void TestUnifiedSearch::appOnlyMaps1to1()
{
    m_appSource.setApps({
        {QStringLiteral("Firefox"),
         QStringLiteral("firefox-icon"),
         QStringLiteral("/x/firefox.desktop"),
         {QStringLiteral("Internet")},
         QStringLiteral("Web Browser"),
         QStringLiteral("firefox"),
         {},
         QStringLiteral("Browse the web"),
         QStringLiteral("Flatpak")},
    });
    settle();
    QCOMPARE(m_unified.rowCount(), 1);

    const auto idx = m_unified.index(0, 0);
    QCOMPARE(idx.data(UnifiedSearchModel::ResultTypeRole).toString(), QStringLiteral("app"));
    QCOMPARE(idx.data(UnifiedSearchModel::NameRole).toString(), QStringLiteral("Firefox"));
    QCOMPARE(idx.data(UnifiedSearchModel::IconRole).toString(), QStringLiteral("firefox-icon"));
    // The Comment by default ("Describe apps by their generic name" is
    // opt-in, appDescribedByGenericNameOptIn).
    QCOMPARE(idx.data(UnifiedSearchModel::SubtextRole).toString(), QStringLiteral("Browse the web"));
    QCOMPARE(idx.data(UnifiedSearchModel::StorageIdRole).toString(), QStringLiteral("firefox"));
    QCOMPARE(idx.data(UnifiedSearchModel::DesktopFileRole).toString(), QStringLiteral("/x/firefox.desktop"));
    QCOMPARE(idx.data(UnifiedSearchModel::InstallSourceRole).toString(), QStringLiteral("Flatpak"));
}

// Opt-in (#210): the GenericName describes an app; the Comment stands in
// where there is none or it only repeats the name - and the other way round
// by default.
void TestUnifiedSearch::appDescribedByGenericNameOptIn()
{
    const auto app = [](const QString &name, const QString &genericName, const QString &comment) {
        return StubApp{name, {}, {}, {}, genericName, name.toLower(), {}, comment, {}};
    };
    m_appSource.setApps({
        app(QStringLiteral("Firefox"), QStringLiteral("Web Browser"), QStringLiteral("Browse the web")),
        app(QStringLiteral("Resolve"), QString(), QStringLiteral("Edit video")),
        app(QStringLiteral("Kate"), QStringLiteral("Kate"), QStringLiteral("Advanced text editor")),
        app(QStringLiteral("Tool"), QStringLiteral("Utility"), QString()),
    });
    settle();
    const auto subtexts = [this]() {
        QStringList out;
        for (int row = 0; row < m_unified.rowCount(); ++row) {
            out << m_unified.index(row, 0).data(UnifiedSearchModel::SubtextRole).toString();
        }
        out.sort();
        return out;
    };
    QCOMPARE(subtexts(),
             (QStringList{QStringLiteral("Advanced text editor"), QStringLiteral("Browse the web"), QStringLiteral("Edit video"), QStringLiteral("Utility")}));

    QSignalSpy changed(&m_unified, &QAbstractItemModel::dataChanged);
    m_unified.setDescribeByGenericName(true);
    QCOMPARE(changed.count(), 1);
    QCOMPARE(subtexts(),
             (QStringList{QStringLiteral("Advanced text editor"), QStringLiteral("Edit video"), QStringLiteral("Utility"), QStringLiteral("Web Browser")}));
    m_unified.setDescribeByGenericName(true);
    QCOMPARE(changed.count(), 1); // no change, no signal
    m_unified.setDescribeByGenericName(false);
}

// Enter right after typing reads the top result before the queued reset has
// run: the rows must be the new search's, not the previous count over new
// data (review 2026-12-13, B1-DS).
void TestUnifiedSearch::aResultReadRightAfterASearchIsTheNewOne()
{
    m_appSource.setApps({
        {QStringLiteral("Firefox"), {}, {}, {}, {}, QStringLiteral("firefox"), {}, {}, {}},
        {QStringLiteral("Kate"), {}, {}, {}, {}, QStringLiteral("kate"), {}, {}, {}},
    });
    m_appFilter.setSearchText(QStringLiteral("firefox"));
    settle();
    QCOMPARE(m_unified.appResultCount(), 1);
    // The next keystrokes: now nothing matches - read at once, as Enter does.
    m_appFilter.setSearchText(QStringLiteral("firefoxz"));
    m_unified.sync();
    QCOMPARE(m_unified.rowCount(), 0);
    QVERIFY(m_unified.get(0).isEmpty());
    // And a search that matches another app reads that one.
    m_appFilter.setSearchText(QStringLiteral("kate"));
    m_unified.sync();
    QCOMPARE(m_unified.get(0).value(QStringLiteral("storageId")).toString(), QStringLiteral("kate"));
    m_appFilter.setSearchText(QString()); // the fixture is shared
    settle();
}

void TestUnifiedSearch::runnerOnlyMapsToDisplayRole()
{
    m_runnerSource.setStringList({QStringLiteral("Calculator")});
    settle();
    QCOMPARE(m_unified.rowCount(), 1);

    const auto idx = m_unified.index(0, 0);
    QCOMPARE(idx.data(UnifiedSearchModel::ResultTypeRole).toString(), QStringLiteral("runner"));
    QCOMPARE(idx.data(UnifiedSearchModel::NameRole).toString(), QStringLiteral("Calculator"));
    // Subtext/category come from dynamic KRunner roles that
    // QStringListModel doesn't expose — read as empty.
    QVERIFY(!idx.data(UnifiedSearchModel::SubtextRole).isValid() || idx.data(UnifiedSearchModel::SubtextRole).toString().isEmpty());
}

void TestUnifiedSearch::appBeforeRunnerInRowOrder()
{
    m_appSource.setApps({
        {QStringLiteral("App1"), {}, {}, {}, {}, QStringLiteral("a1"), {}, {}, {}},
        {QStringLiteral("App2"), {}, {}, {}, {}, QStringLiteral("a2"), {}, {}, {}},
    });
    settle();
    m_runnerSource.setStringList({QStringLiteral("Runner1")});
    settle();

    QCOMPARE(m_unified.rowCount(), 3);
    QCOMPARE(m_unified.index(0, 0).data(UnifiedSearchModel::ResultTypeRole).toString(), QStringLiteral("app"));
    QCOMPARE(m_unified.index(1, 0).data(UnifiedSearchModel::ResultTypeRole).toString(), QStringLiteral("app"));
    QCOMPARE(m_unified.index(2, 0).data(UnifiedSearchModel::ResultTypeRole).toString(), QStringLiteral("runner"));
}

void TestUnifiedSearch::shortcutNumberCapsAtNine()
{
    QVector<StubApp> apps;
    for (int i = 0; i < 12; ++i) {
        apps.append({QStringLiteral("App%1").arg(i), {}, {}, {}, {}, QStringLiteral("a%1").arg(i), {}, {}, {}});
    }
    m_appSource.setApps(apps);
    settle();

    for (int row = 0; row < 9; ++row) {
        QCOMPARE(m_unified.index(row, 0).data(UnifiedSearchModel::ShortcutNumberRole).toInt(), row + 1);
    }
    for (int row = 9; row < 12; ++row) {
        QCOMPARE(m_unified.index(row, 0).data(UnifiedSearchModel::ShortcutNumberRole).toInt(), 0);
    }
}

void TestUnifiedSearch::sourceIndexRelativeToEachSide()
{
    m_appSource.setApps({
        {QStringLiteral("App1"), {}, {}, {}, {}, QStringLiteral("a1"), {}, {}, {}},
        {QStringLiteral("App2"), {}, {}, {}, {}, QStringLiteral("a2"), {}, {}, {}},
    });
    settle();
    m_runnerSource.setStringList({QStringLiteral("Runner1"), QStringLiteral("Runner2")});
    settle();

    // App rows: sourceIndex == row.
    QCOMPARE(m_unified.index(0, 0).data(UnifiedSearchModel::SourceIndexRole).toInt(), 0);
    QCOMPARE(m_unified.index(1, 0).data(UnifiedSearchModel::SourceIndexRole).toInt(), 1);
    // Runner rows: sourceIndex == row - appCount.
    QCOMPARE(m_unified.index(2, 0).data(UnifiedSearchModel::SourceIndexRole).toInt(), 0);
    QCOMPARE(m_unified.index(3, 0).data(UnifiedSearchModel::SourceIndexRole).toInt(), 1);
}

void TestUnifiedSearch::resultTypeReflectsRowSide()
{
    m_appSource.setApps({
        {QStringLiteral("App1"), {}, {}, {}, {}, QStringLiteral("a1"), {}, {}, {}},
    });
    settle();
    m_runnerSource.setStringList({QStringLiteral("Runner1")});
    settle();

    QCOMPARE(m_unified.index(0, 0).data(UnifiedSearchModel::ResultTypeRole).toString(), QStringLiteral("app"));
    QCOMPARE(m_unified.index(1, 0).data(UnifiedSearchModel::ResultTypeRole).toString(), QStringLiteral("runner"));
}

void TestUnifiedSearch::getReturnsAllRolesForRow()
{
    m_appSource.setApps({
        {QStringLiteral("Kate"), QStringLiteral("kate-icon"), QStringLiteral("/x/kate.desktop"), {}, {}, QStringLiteral("kate"), {}, {}, {}},
    });
    settle();
    const auto map = m_unified.get(0);
    QCOMPARE(map.value(QStringLiteral("name")).toString(), QStringLiteral("Kate"));
    QCOMPARE(map.value(QStringLiteral("iconName")).toString(), QStringLiteral("kate-icon"));
    QCOMPARE(map.value(QStringLiteral("storageId")).toString(), QStringLiteral("kate"));
    QCOMPARE(map.value(QStringLiteral("resultType")).toString(), QStringLiteral("app"));
}

// The search list's selection (SearchSelection) names a row by this model's
// roles: an app by its storage id, a runner result by its category, name and
// subtext (review 2026-12-14 second round, R1-DS (F1); B8-GLM read every role
// per row for it).
void TestUnifiedSearch::resultKeyNamesTheResult()
{
    m_appSource.setApps({
        {QStringLiteral("Kate"), {}, {}, {}, {}, QStringLiteral("kate"), {}, {}, {}},
    });
    settle();
    m_runnerSource.setStringList({QStringLiteral("Calculator")});
    settle();
    SearchSelection selection;
    selection.setModel(&m_unified);
    QCOMPARE(selection.keyAt(0), QStringLiteral("app:kate"));
    QCOMPARE(selection.keyAt(1), QStringLiteral("run:\nCalculator\n"));
    QVERIFY(selection.keyAt(2).isEmpty());
    QVERIFY(selection.keyAt(-1).isEmpty());
}

// The section a row is listed under: the model names it, ready to show - the
// view kept a private string protocol with it ("applications", "plasma:"
// + the runner's category) and made the label itself (review 2026-12-14
// second round, F17-DS). A runner's category is text: markup in it cannot
// open a tag (review 2026-12-13, B4-DS).
// Favourites the search finds that are no app - a file, a web link
// (#243) - are ranked with the apps but listed in their own section,
// after the apps and before the runners; launched through the app model
// row they are (SourceIndexRole).
void TestUnifiedSearch::favouritesFoundHaveTheirOwnSection()
{
    QTemporaryDir dir;
    const QString notes = dir.filePath(QStringLiteral("kobold-notes.txt"));
    QFile file(notes);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.close();
    StubApp document{QStringLiteral("kobold-notes.txt"), {}, {}, {}, {}, notes, {}, notes, {}};
    document.outsideMenu = true;
    m_appSource.setApps({document, {QStringLiteral("Kobold Tool"), {}, {}, {}, {}, QStringLiteral("kobold.desktop"), {}, {}, {}}});
    m_appFilter.setFavoriteApps({notes});
    m_appFilter.setSearchText(QStringLiteral("kobold"));
    settle();
    m_runnerSource.setStringList({QStringLiteral("Kobold runner")});
    settle();
    QCOMPARE(m_unified.appResultCount(), 1);
    QCOMPARE(m_unified.favoriteResultCount(), 1);
    QCOMPARE(m_unified.rowCount(), 3);
    const auto at = [this](int row, int role) {
        return m_unified.index(row, 0).data(role);
    };
    QCOMPARE(at(0, UnifiedSearchModel::StorageIdRole).toString(), QStringLiteral("kobold.desktop"));
    QCOMPARE(at(0, UnifiedSearchModel::SectionRole).toString(), QStringLiteral("Applications"));
    QCOMPARE(at(1, UnifiedSearchModel::StorageIdRole).toString(), notes);
    QCOMPARE(at(1, UnifiedSearchModel::SectionRole).toString(), UnifiedSearchModel::favoritesSectionLabel());
    QCOMPARE(at(1, UnifiedSearchModel::ResultTypeRole).toString(), QStringLiteral("app"));
    const int source = at(1, UnifiedSearchModel::SourceIndexRole).toInt();
    QCOMPARE(m_appFilter.index(source, 0).data(AppModel::StorageIdRole).toString(), notes);
    QCOMPARE(at(2, UnifiedSearchModel::NameRole).toString(), QStringLiteral("Kobold runner"));
    // A runner row changed in place is announced at its row - after the
    // apps and the favourites.
    QSignalSpy changed(&m_unified, &QAbstractItemModel::dataChanged);
    m_runnerSource.setData(m_runnerSource.index(0, 0), QStringLiteral("Kobold runner 2"));
    QVERIFY(!changed.isEmpty());
    QCOMPARE(changed.last().at(0).value<QModelIndex>().row(), 2);
    m_appFilter.setSearchText(QString()); // the fixture is shared
    m_appFilter.setFavoriteApps({});
}

void TestUnifiedSearch::sectionsAreLabelledByTheModel()
{
    QCOMPARE(UnifiedSearchModel::sectionLabel(true, QString()), QStringLiteral("Applications"));
    QCOMPARE(UnifiedSearchModel::sectionLabel(false, QStringLiteral("Calculator")), QStringLiteral("Plasma Plugins (Calculator)"));
    QCOMPARE(UnifiedSearchModel::sectionLabel(false, QString()), QStringLiteral("Plasma Plugins"));
    // KRunner's own services runner says "Applications" too: never our section.
    QVERIFY(UnifiedSearchModel::sectionLabel(false, QStringLiteral("Applications")) != UnifiedSearchModel::sectionLabel(true, QString()));
    const QString markup = UnifiedSearchModel::sectionLabel(false, QStringLiteral("<img src=\"http://x\"/>Calc"));
    QVERIFY2(!markup.contains(QLatin1String("<img")), qPrintable(markup));
    QVERIFY(markup.contains(QLatin1String("Calc")));

    m_appSource.setApps({{QStringLiteral("Kate"), {}, {}, {}, {}, QStringLiteral("kate"), {}, {}, {}}});
    settle();
    m_runnerSource.setStringList({QStringLiteral("Calc")});
    settle();
    QCOMPARE(m_unified.index(0, 0).data(UnifiedSearchModel::SectionRole).toString(), QStringLiteral("Applications"));
    QCOMPARE(m_unified.index(1, 0).data(UnifiedSearchModel::SectionRole).toString(), QStringLiteral("Plasma Plugins"));
    QVERIFY(m_unified.index(0, 0).data(UnifiedSearchModel::CategoryRole).toString().isEmpty());
}

void TestUnifiedSearch::dataReturnsEmptyForInvalidIndex()
{
    m_appSource.setApps({
        {QStringLiteral("A"), {}, {}, {}, {}, QStringLiteral("a"), {}, {}, {}},
    });
    settle();
    QVERIFY(!m_unified.index(-1, 0).isValid());
    QVERIFY(m_unified.data(m_unified.index(99, 0), UnifiedSearchModel::NameRole).toString().isEmpty());
}

void TestUnifiedSearch::roleNamesContainsAllPublicRoles()
{
    const auto names = m_unified.roleNames();
    QVERIFY(names.values().contains(QByteArray("name")));
    QVERIFY(names.values().contains(QByteArray("iconName")));
    QVERIFY(names.values().contains(QByteArray("resultType")));
    QVERIFY(names.values().contains(QByteArray("shortcutNumber")));
    QVERIFY(names.values().contains(QByteArray("sourceIndex")));
}

void TestUnifiedSearch::runnerActionsEmptyForAppRow()
{
    StubApp app;
    app.name = QStringLiteral("A");
    app.desktopFile = QStringLiteral("a.desktop");
    app.storageId = QStringLiteral("a.desktop");
    m_appSource.setApps({app});
    settle();
    m_runnerSource.setStringList({QStringLiteral("calc")});
    settle();
    QCOMPARE(m_unified.runnerActions(0), QVariantList());
}

void TestUnifiedSearch::runnerActionsEmptyForOutOfRangeRow()
{
    QCOMPARE(m_unified.runnerActions(-1), QVariantList());
    QCOMPARE(m_unified.runnerActions(999), QVariantList());
}

// KRunner's roles are found by name: a source with KRunner's role numbers and
// names hands its subtext, category, multi-line flag and desktop file through
// to the row (review 2026-12-27, B3-DS). Not a ResultsModel itself: making one
// loads every installed runner.
void TestUnifiedSearch::krunnersRolesReachTheRow()
{
    using KRunner::ResultsModel;
    QStandardItemModel shaped;
    shaped.setItemRoleNames({{Qt::DisplayRole, QByteArrayLiteral("display")},
                             {ResultsModel::CategoryRole, QByteArrayLiteral("category")},
                             {ResultsModel::SubtextRole, QByteArrayLiteral("subtext")},
                             {ResultsModel::ActionsRole, QByteArrayLiteral("actions")},
                             {ResultsModel::MultiLineRole, QByteArrayLiteral("multiLine")},
                             {ResultsModel::UrlsRole, QByteArrayLiteral("urls")}});
    auto *item = new QStandardItem(QStringLiteral("Firefox"));
    item->setData(QStringLiteral("Browse the web"), ResultsModel::SubtextRole);
    item->setData(QStringLiteral("Applications"), ResultsModel::CategoryRole);
    item->setData(true, ResultsModel::MultiLineRole);
    item->setData(QVariant::fromValue(QList<QUrl>{QUrl::fromLocalFile(QStringLiteral("/usr/share/applications/firefox.desktop"))}), ResultsModel::UrlsRole);
    shaped.appendRow(item);
    const auto backToTheFixture = qScopeGuard([this] {
        m_runnerFilter.setSourceModel(&m_runnerSource);
        m_unified.setRunnerModel(&m_runnerFilter);
    });
    m_runnerFilter.setSourceModel(&shaped);
    settle();

    QCOMPARE(m_unified.rowCount(), 1);
    const QModelIndex row = m_unified.index(0, 0);
    QCOMPARE(row.data(UnifiedSearchModel::NameRole).toString(), QStringLiteral("Firefox"));
    QCOMPARE(row.data(UnifiedSearchModel::SubtextRole).toString(), QStringLiteral("Browse the web"));
    QCOMPARE(row.data(UnifiedSearchModel::CategoryRole).toString(), QStringLiteral("Applications"));
    QVERIFY(row.data(UnifiedSearchModel::MultiLineRole).toBool());
    QCOMPARE(row.data(UnifiedSearchModel::DesktopFileRole).toString(), QStringLiteral("/usr/share/applications/firefox.desktop"));
}

void TestUnifiedSearch::runnerActionsUnwrapsAndSkipsEmpty()
{
    RunnerActionsStubModel rich;
    // Back to the shared fixture however the test ends, before the local
    // model goes: a failed compare left the proxy on a destroyed model
    // (review 2026-12-15, B6-SO).
    const auto backToTheFixture = qScopeGuard([this] {
        m_runnerFilter.setSourceModel(&m_runnerSource);
        m_unified.setRunnerModel(&m_runnerFilter);
    });
    const KRunner::Action valid(QStringLiteral("act1"), QStringLiteral("icon1"), QStringLiteral("Do Thing"));
    const KRunner::Action empty; // id + text empty → dropped by the unwrap filter
    rich.setRows({
        {QStringLiteral("calc"), {QVariant::fromValue(empty), QVariant::fromValue(valid)}},
    });
    // The runner filter's source swapped, as KRunner's results come and go
    // (RunnerService): its roles are read again on their own - no second
    // setRunnerModel (the source from init() had no "actions" role).
    m_runnerFilter.setSourceModel(&rich);
    settle();

    // Row 0 is the runner row (no apps). The empty action is skipped; the valid
    // one is unwrapped into {id, icon, text}.
    const auto actions = m_unified.runnerActions(0);
    QCOMPARE(actions.size(), 1);
    const auto map = actions.first().toMap();
    QCOMPARE(map.value(QStringLiteral("id")).toString(), QStringLiteral("act1"));
    QCOMPARE(map.value(QStringLiteral("icon")).toString(), QStringLiteral("icon1"));
    QCOMPARE(map.value(QStringLiteral("text")).toString(), QStringLiteral("Do Thing"));
    // Its index is KRunner's - in the list with the empty one - which is what
    // runAction() takes; the shown position (0) would run the empty one
    // (review 2026-12-13, B1-GLM).
    QCOMPARE(map.value(QStringLiteral("index")).toInt(), 1);

    // The count role mirrors the unwrap, also skipping the empty action.
    QCOMPARE(m_unified.data(m_unified.index(0, 0), UnifiedSearchModel::RunnerActionsCountRole).toInt(), 1);
}

// rowCount() must only change together with what the view is told: between a
// source change and the queued update it keeps the old count. The update is
// row for row, never a reset: the list keeps its rows and fills them anew,
// where it built all of them again at each key typed.
void TestUnifiedSearch::rowsAreUpdatedInPlace()
{
    QAbstractItemModelTester tester(&m_unified, QAbstractItemModelTester::FailureReportingMode::QtTest);
    QSignalSpy resets(&m_unified, &QAbstractItemModel::modelReset);
    QSignalSpy inserted(&m_unified, &QAbstractItemModel::rowsInserted);
    QSignalSpy removed(&m_unified, &QAbstractItemModel::rowsRemoved);
    QSignalSpy changed(&m_unified, &QAbstractItemModel::dataChanged);
    const auto name = [this](int row) {
        return m_unified.index(row, 0).data(UnifiedSearchModel::NameRole).toString();
    };
    QCOMPARE(m_unified.rowCount(), 0);

    m_runnerSource.setStringList({QStringLiteral("Runner1"), QStringLiteral("Runner2")});
    QCOMPARE(m_unified.rowCount(), 0);
    QCOMPARE(m_unified.runnerResultCount(), 0);
    settle();
    QCOMPARE(m_unified.rowCount(), 2);
    QCOMPARE(m_unified.runnerResultCount(), 2);
    QCOMPARE(inserted.count(), 1);

    // Fewer: the last row goes, the one kept is another result now.
    m_runnerSource.setStringList({QStringLiteral("Other")});
    settle();
    QCOMPARE(removed.count(), 1);
    QCOMPARE(removed.at(0).at(1).toInt(), 1);
    QCOMPARE(changed.count(), 1);
    QCOMPARE(changed.at(0).at(0).toModelIndex().row(), 0);
    QCOMPARE(changed.at(0).at(1).toModelIndex().row(), 0);
    QCOMPARE(name(0), QStringLiteral("Other"));

    // An app comes before it.
    m_appSource.setApps({{QStringLiteral("App1"), {}, {}, {}, {}, QStringLiteral("a1"), {}, {}, {}}});
    settle();
    QCOMPARE(inserted.count(), 2);
    QCOMPARE(name(0), QStringLiteral("App1"));
    QCOMPARE(name(1), QStringLiteral("Other"));
    m_appSource.setApps({});

    // Rows the source dropped before the update arrives read as empty.
    m_runnerSource.setStringList({});
    QCOMPARE(m_unified.rowCount(), 2);
    QVERIFY(!m_unified.index(1, 0).data(UnifiedSearchModel::NameRole).isValid());
    settle();
    QCOMPARE(m_unified.rowCount(), 0);
    QCOMPARE(resets.count(), 0);
}

// KRunner replaces a category's matches in place (dataChanged, no reset)
// when a runner re-delivers the same number of results. The list must be
// told, or it keeps showing the old text while the row already launches the
// new match.
void TestUnifiedSearch::inPlaceRunnerUpdateIsAnnounced()
{
    m_appSource.setApps({
        {QStringLiteral("App1"), {}, {}, {}, {}, QStringLiteral("a1"), {}, {}, {}},
        {QStringLiteral("App2"), {}, {}, {}, {}, QStringLiteral("a2"), {}, {}, {}},
    });
    m_runnerSource.setStringList({QStringLiteral("Old result")});
    QCoreApplication::processEvents(); // the queued reset

    QSignalSpy changed(&m_unified, &QAbstractItemModel::dataChanged);
    QVERIFY(m_runnerSource.setData(m_runnerSource.index(0), QStringLiteral("New result")));

    QVERIFY(changed.count() >= 1);
    const auto args = changed.constLast();
    const int first = args.at(0).value<QModelIndex>().row();
    const int last = args.at(1).value<QModelIndex>().row();
    QVERIFY2(first <= 2 && last >= 2, "covers the runner row after the two apps");
    QCOMPARE(m_unified.index(2, 0).data(UnifiedSearchModel::NameRole).toString(), QStringLiteral("New result"));
}

// A runner names its own icon (any app can ship a D-Bus runner): a URL is
// dropped, as Kirigami.Icon would fetch it; a name is kept (review
// 2026-12-14, F13-MI).
void TestUnifiedSearch::aRunnerIconIsNeverAUrl()
{
    QStandardItemModel source;
    // Back to the shared fixture however the test ends, before the local
    // model goes: a failed compare left the proxy on a destroyed model
    // (review 2026-12-15, B6-SO).
    const auto backToTheFixture = qScopeGuard([this] {
        m_runnerFilter.setSourceModel(&m_runnerSource);
        m_unified.setRunnerModel(&m_runnerFilter);
    });
    auto *remote = new QStandardItem(QStringLiteral("Remote"));
    remote->setData(QStringLiteral("https://example.org/icon.png"), Qt::DecorationRole);
    auto *named = new QStandardItem(QStringLiteral("Named"));
    named->setData(QStringLiteral("firefox"), Qt::DecorationRole);
    source.appendRow(remote);
    source.appendRow(named);
    m_runnerFilter.setSourceModel(&source);
    m_unified.setRunnerModel(&m_runnerFilter);
    settle();
    QCOMPARE(m_unified.index(0, 0).data(UnifiedSearchModel::IconRole).toString(), QString());
    QCOMPARE(m_unified.index(1, 0).data(UnifiedSearchModel::IconRole).toString(), QStringLiteral("firefox"));
}

QTEST_MAIN(TestUnifiedSearch)
#include "test_unified_search.moc"
