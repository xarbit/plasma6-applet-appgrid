/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Tests for RunnerFilterModel: dedup of KRunner results whose .desktop
    file is a visible app result. Verifies cache rebuild on source changes
    and that the file, not the name, decides.
*/

#include <QCoreApplication>
#include <QSignalSpy>
#include <QTest>
#include <QUrl>

#include "apps/appfiltermodel.h"
#include "search/runnerfiltermodel.h"
#include "stubappmodel.h"

// Minimal KRunner-shaped source exposing a "urls" role (QList<QUrl>) alongside
// DisplayRole, so the hidden-app dedup branch (which reads urls -> .desktop id)
// is actually reachable. QStringListModel can't carry the urls role.
class RunnerStubModel : public QAbstractListModel
{
public:
    static constexpr int UrlsRole = Qt::UserRole + 1;
    struct Row {
        QString display;
        QList<QUrl> urls;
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
        if (role == UrlsRole) {
            return QVariant::fromValue(r.urls);
        }
        return {};
    }

    QHash<int, QByteArray> roleNames() const override
    {
        return {{Qt::DisplayRole, QByteArrayLiteral("display")}, {UrlsRole, QByteArrayLiteral("urls")}};
    }

private:
    QVector<Row> m_rows;
};

class TestRunnerFilter : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void init();
    void hidesRunnerRowOfVisibleApp();
    void desktopFileDecidesNotName();
    void keepsRunnerRowWhenNoAppMatches();
    void rebuildsCacheOnAppSourceReset();
    void rebuildsCacheOnAppRowsInserted();
    void hidesHiddenRunnerRowByDesktopId();
    void keepsHiddenRunnerRowWhenSearchShowsHidden();
    void keepsNonAppRowNamedLikeAnApp();
    void swappingTheAppModelLeavesTheOldOne();

private:
    StubAppModel m_appSource;
    AppFilterModel m_appFilter;
    RunnerStubModel m_runnerSource;
    RunnerFilterModel m_runnerFilter;

    // Rows as the services runner returns apps: the name, and the .desktop
    // file in urls.
    void setRunnerApps(const QStringList &names)
    {
        QVector<RunnerStubModel::Row> rows;
        for (const auto &name : names) {
            rows.append({name, {QUrl::fromLocalFile(QStringLiteral("/usr/share/applications/") + name.toLower() + QStringLiteral(".desktop"))}});
        }
        m_runnerSource.setRows(rows);
    }
};

void TestRunnerFilter::init()
{
    m_appFilter.setHiddenApps({});
    m_appFilter.setSearchShowsHidden(false); // a test turns it on
    m_appSource.setApps({});
    m_appFilter.setSourceModel(&m_appSource);
    m_runnerSource.setRows({});
    m_runnerFilter.setSourceModel(&m_runnerSource);
    m_runnerFilter.setAppModel(&m_appFilter);
}

void TestRunnerFilter::hidesRunnerRowOfVisibleApp()
{
    m_appSource.setApps({
        {QStringLiteral("Firefox"), {}, {}, {}, {}, QStringLiteral("firefox.desktop"), {}, {}, {}},
    });
    setRunnerApps({QStringLiteral("Firefox"), QStringLiteral("Calculator")});

    QCOMPARE(m_runnerFilter.rowCount(), 1);
    QCOMPARE(m_runnerFilter.index(0, 0).data(Qt::DisplayRole).toString(), QStringLiteral("Calculator"));
}

void TestRunnerFilter::desktopFileDecidesNotName()
{
    m_appSource.setApps({
        {QStringLiteral("Firefox"), {}, {}, {}, {}, QStringLiteral("firefox.desktop"), {}, {}, {}},
    });
    m_runnerSource.setRows({
        // The visible app, under another title: a duplicate.
        {QStringLiteral("Firefox Web Browser"), {QUrl::fromLocalFile(QStringLiteral("/usr/share/applications/firefox.desktop"))}},
        // Another app with the same name (the Flatpak): not a duplicate.
        {QStringLiteral("Firefox"), {QUrl::fromLocalFile(QStringLiteral("/var/lib/flatpak/exports/share/applications/org.mozilla.firefox.desktop"))}},
    });

    QCOMPARE(m_runnerFilter.rowCount(), 1);
    QCOMPARE(m_runnerFilter.index(0, 0).data(RunnerStubModel::UrlsRole).value<QList<QUrl>>().first().fileName(), QStringLiteral("org.mozilla.firefox.desktop"));
}

void TestRunnerFilter::keepsRunnerRowWhenNoAppMatches()
{
    m_appSource.setApps({
        {QStringLiteral("Kate"), {}, {}, {}, {}, QStringLiteral("kate.desktop"), {}, {}, {}},
    });
    setRunnerApps({QStringLiteral("Calculator"), QStringLiteral("Disks")});

    QCOMPARE(m_runnerFilter.rowCount(), 2);
}

void TestRunnerFilter::rebuildsCacheOnAppSourceReset()
{
    setRunnerApps({QStringLiteral("Kate")});
    QCOMPARE(m_runnerFilter.rowCount(), 1);

    m_appSource.setApps({
        {QStringLiteral("Kate"), {}, {}, {}, {}, QStringLiteral("kate.desktop"), {}, {}, {}},
    });
    // A burst of app-model signals refilters once, on the next event-loop
    // pass (review 2026-12-14, B8-DS).
    QCOMPARE(m_runnerFilter.rowCount(), 1);
    QCoreApplication::processEvents();
    QCOMPARE(m_runnerFilter.rowCount(), 0);

    m_appSource.setApps({});
    QCoreApplication::processEvents();
    QCOMPARE(m_runnerFilter.rowCount(), 1);
}

void TestRunnerFilter::rebuildsCacheOnAppRowsInserted()
{
    setRunnerApps({QStringLiteral("Kate"), QStringLiteral("Firefox")});
    QCOMPARE(m_runnerFilter.rowCount(), 2);

    m_appSource.setApps({
        {QStringLiteral("Firefox"), {}, {}, {}, {}, QStringLiteral("firefox.desktop"), {}, {}, {}},
    });
    QCoreApplication::processEvents();
    QCOMPARE(m_runnerFilter.rowCount(), 1);
    QCOMPARE(m_runnerFilter.index(0, 0).data(Qt::DisplayRole).toString(), QStringLiteral("Kate"));
}

// A KRunner row for a hidden app (resolved via its urls -> .desktop id) drops
// out when searchShowsHidden is off, mirroring AppFilterModel. This exercises
// the storageIdFromRow / isHidden branch that QStringListModel couldn't reach.
void TestRunnerFilter::hidesHiddenRunnerRowByDesktopId()
{
    RunnerStubModel rich;
    rich.setRows({
        {QStringLiteral("Firefox"), {QUrl(QStringLiteral("file:///usr/share/applications/firefox.desktop"))}},
        {QStringLiteral("Calculator"), {QUrl(QStringLiteral("file:///usr/share/applications/calc.desktop"))}},
    });
    m_runnerFilter.setSourceModel(&rich);
    m_appFilter.setHiddenApps({QStringLiteral("firefox.desktop")});

    // searchShowsHidden defaults off → the hidden row drops, the other stays.
    QCOMPARE(m_runnerFilter.rowCount(), 1);
    QCOMPARE(m_runnerFilter.index(0, 0).data(Qt::DisplayRole).toString(), QStringLiteral("Calculator"));
}

void TestRunnerFilter::keepsHiddenRunnerRowWhenSearchShowsHidden()
{
    RunnerStubModel rich;
    rich.setRows({
        {QStringLiteral("Firefox"), {QUrl(QStringLiteral("file:///usr/share/applications/firefox.desktop"))}},
    });
    m_runnerFilter.setSourceModel(&rich);
    m_appFilter.setHiddenApps({QStringLiteral("firefox.desktop")});
    m_appFilter.setSearchShowsHidden(true);

    // Knob on → the hidden gate is skipped, the row survives.
    QCOMPARE(m_runnerFilter.rowCount(), 1);
}

// Only the services runner's copy of an app is a duplicate. A row that is
// not an app - an open window titled "Steam" (windows runner), a file
// named "Steam" - is a different result and stays.
void TestRunnerFilter::keepsNonAppRowNamedLikeAnApp()
{
    m_appSource.setApps({
        {QStringLiteral("Steam"), {}, {}, {}, {}, QStringLiteral("steam.desktop"), {}, {}, {}},
    });
    m_runnerSource.setRows({
        {QStringLiteral("Steam"), {QUrl::fromLocalFile(QStringLiteral("/usr/share/applications/steam.desktop"))}},
        {QStringLiteral("Steam"), {}},
        {QStringLiteral("Steam"), {QUrl::fromLocalFile(QStringLiteral("/home/u/Games/Steam"))}},
    });

    QCOMPARE(m_runnerFilter.rowCount(), 2);
}

// A new app model replaces the old one: the dedup follows the new model,
// and a change in the old one no longer reaches the filter.
void TestRunnerFilter::swappingTheAppModelLeavesTheOldOne()
{
    m_appSource.setApps({
        {QStringLiteral("Firefox"), {}, {}, {}, {}, QStringLiteral("firefox.desktop"), {}, {}, {}},
    });
    setRunnerApps({QStringLiteral("Firefox")});
    QCOMPARE(m_runnerFilter.rowCount(), 0);

    StubAppModel otherSource;
    AppFilterModel other;
    other.setSourceModel(&otherSource);
    m_runnerFilter.setAppModel(&other);
    QCOMPARE(m_runnerFilter.rowCount(), 1); // nothing visible in the new one

    QSignalSpy refiltered(&m_runnerFilter, &QAbstractItemModel::rowsRemoved);
    m_appSource.setApps({
        {QStringLiteral("Firefox"), {}, {}, {}, {}, QStringLiteral("firefox.desktop"), {}, {}, {}},
        {QStringLiteral("Kate"), {}, {}, {}, {}, QStringLiteral("kate.desktop"), {}, {}, {}},
    });
    QCOMPARE(m_runnerFilter.rowCount(), 1);
    QCOMPARE(refiltered.count(), 0);

    m_runnerFilter.setAppModel(&m_appFilter); // back, for the next test
}

QTEST_MAIN(TestRunnerFilter)
#include "test_runner_filter.moc"
