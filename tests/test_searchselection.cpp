/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    SearchSelection: the search results' selected row, in one place (review
    2026-12-14 second round, R1-DS (F1)). The rules the result list worked
    out in QML from its count changes (QA2, QA12), on a list model that is
    rebuilt (reset) as the search model is, and grows row by row as a plain
    list does.
*/

#include "search/searchselection.h"

#include <QAbstractListModel>
#include <QSignalSpy>
#include <QTest>

namespace
{
struct Row {
    QString storageId;
    QString name;
    QString category;
    QString resultType = {}; // "runner", or an app
};

class Rows : public QAbstractListModel
{
public:
    int rowCount(const QModelIndex &parent = {}) const override
    {
        return parent.isValid() ? 0 : int(m_rows.size());
    }
    QVariant data(const QModelIndex &index, int role) const override
    {
        const Row &r = m_rows.at(index.row());
        switch (role) {
        case Qt::UserRole:
            return r.storageId;
        case Qt::UserRole + 1:
            return r.name;
        case Qt::UserRole + 2:
            return r.category;
        case Qt::UserRole + 3:
            return r.resultType;
        default:
            return {};
        }
    }
    QHash<int, QByteArray> roleNames() const override
    {
        return {{Qt::UserRole, "storageId"}, {Qt::UserRole + 1, "name"}, {Qt::UserRole + 2, "category"}, {Qt::UserRole + 3, "resultType"}};
    }
    // As the search model rebuilds: one reset.
    void rebuild(const QList<Row> &rows)
    {
        beginResetModel();
        m_rows = rows;
        endResetModel();
    }
    // As a list fills: rows inserted at the end.
    void append(const Row &row)
    {
        beginInsertRows({}, int(m_rows.size()), int(m_rows.size()));
        m_rows.append(row);
        endInsertRows();
    }

private:
    QList<Row> m_rows;
};

Row app(const char *id)
{
    return {QString::fromLatin1(id), QString::fromLatin1(id), {}};
}
Row runner(const char *name, const char *category)
{
    return {{}, QString::fromLatin1(name), QString::fromLatin1(category)};
}
}

class TestSearchSelection : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    // A new query selects its top row when its rows come, and says so (the
    // list then anchors the hover gate afresh).
    void aNewQuerySelectsTheTop()
    {
        Rows rows;
        SearchSelection selection;
        selection.setModel(&rows);
        QSignalSpy restarted(&selection, &SearchSelection::restarted);
        selection.setQuery(QStringLiteral("fire"));
        rows.rebuild({app("a"), app("b"), app("c")});
        QCOMPARE(selection.currentRow(), 0);
        QCOMPARE(restarted.count(), 1);
        selection.choose(2);
        selection.setQuery(QStringLiteral("firew"));
        rows.rebuild({app("b"), app("c")});
        QCOMPARE(selection.currentRow(), 0);
        QCOMPARE(restarted.count(), 2);
    }

    // Two results of a runner that name one app's .desktop file (its jump
    // list actions): the one chosen stays chosen as the list rebuilds - they
    // shared a key, and the first took it (review 2026-12-21, B1).
    void twoRunnerResultsOfOneApp()
    {
        const auto action = [](const char *name) {
            return Row{QStringLiteral("firefox.desktop"), QString::fromLatin1(name), QStringLiteral("Applications"), QStringLiteral("runner")};
        };
        Rows rows;
        SearchSelection selection;
        selection.setModel(&rows);
        selection.setQuery(QStringLiteral("window"));
        rows.rebuild({action("New Window"), action("New Private Window")});
        selection.choose(1);
        rows.rebuild({action("New Window"), action("New Private Window"), runner("window.txt", "Files")});
        QCOMPARE(selection.currentRow(), 1);
    }

    // Outer spaces do not make a new query; blank is none: nothing selected.
    void blankIsNoQuery()
    {
        Rows rows;
        SearchSelection selection;
        selection.setModel(&rows);
        selection.setQuery(QStringLiteral("kate"));
        rows.rebuild({app("a"), app("b")});
        selection.choose(1);
        QSignalSpy restarted(&selection, &SearchSelection::restarted);
        selection.setQuery(QStringLiteral(" kate "));
        rows.rebuild({app("a"), app("b")});
        QCOMPARE(restarted.count(), 0);
        QCOMPARE(selection.currentRow(), 1);
        selection.setQuery(QStringLiteral("  "));
        QCOMPARE(selection.currentRow(), -1);
    }

    // Results that come later for the same query leave the chosen row (QA2's
    // late runner rows; a plain list growing).
    void lateResultsKeepTheChosenRow()
    {
        Rows rows;
        SearchSelection selection;
        selection.setModel(&rows);
        selection.setQuery(QStringLiteral("fire"));
        rows.append(app("firefox"));
        rows.append(app("firewall"));
        rows.append(app("firejail"));
        QCOMPARE(selection.currentRow(), 0);
        selection.choose(2);
        rows.append(runner("firefox bookmark", "Bookmarks"));
        QCOMPARE(selection.currentRow(), 2);
    }

    // QA2: a rebuild that re-ranks keeps the chosen result - an app by its
    // storage id, a runner result by its category and name.
    void aRebuildKeepsTheChosenResult()
    {
        Rows rows;
        SearchSelection selection;
        selection.setModel(&rows);
        selection.setQuery(QStringLiteral("browser"));
        rows.rebuild({app("sqlitebrowser"), app("ecosia")});
        selection.choose(1);
        rows.rebuild({app("ecosia"), app("sqlitebrowser")});
        QCOMPARE(selection.currentRow(), 0);
        rows.rebuild({app("x"), app("sqlitebrowser"), app("ecosia")});
        QCOMPARE(selection.currentRow(), 2);

        selection.setQuery(QStringLiteral("2+2"));
        rows.rebuild({runner("2+2.txt", "Files"), runner("4", "Calculator")});
        selection.choose(1);
        rows.rebuild({runner("4", "Calculator"), runner("2+2.txt", "Files")});
        QCOMPARE(selection.currentRow(), 0);
    }

    // The chosen result gone: the row stays where it was, within range.
    void aRebuildWithoutTheResultKeepsTheRow()
    {
        Rows rows;
        SearchSelection selection;
        selection.setModel(&rows);
        selection.setQuery(QStringLiteral("browser"));
        rows.rebuild({app("a"), app("b")});
        selection.choose(1);
        rows.rebuild({app("c"), app("a")});
        QCOMPARE(selection.currentRow(), 1);
        rows.rebuild({app("c")});
        QCOMPARE(selection.currentRow(), 0); // within range
        rows.rebuild({});
        QCOMPARE(selection.currentRow(), -1);
    }

    // QA12: the top row the selection took by itself is no choice: better
    // results arriving leave the selection on the top. A starred (chosen)
    // top row is followed.
    void theTopPickStaysOnTop()
    {
        Rows rows;
        SearchSelection selection;
        selection.setModel(&rows);
        selection.setQuery(QStringLiteral("t"));
        rows.rebuild({app("tab"), app("tub")});
        rows.rebuild({app("t"), app("tab"), app("tub")});
        QCOMPARE(selection.currentRow(), 0);
        QCOMPARE(selection.keyAt(0), QStringLiteral("app:t"));
        selection.choose(0); // the star on the top row
        rows.rebuild({app("tab"), app("t"), app("tub")});
        QCOMPARE(selection.keyAt(selection.currentRow()), QStringLiteral("app:t"));
    }

    // Back to the top, as on open: not a choice, so not followed.
    void selectTopIsNoChoice()
    {
        Rows rows;
        SearchSelection selection;
        selection.setModel(&rows);
        selection.setQuery(QStringLiteral("k"));
        rows.rebuild({app("a"), app("b")});
        selection.choose(1);
        selection.selectTop();
        QCOMPARE(selection.currentRow(), 0);
        rows.rebuild({app("b"), app("a")});
        QCOMPARE(selection.currentRow(), 0);
    }

    // A row out of range is no choice.
    void anOutOfRangeChoiceIsIgnored()
    {
        Rows rows;
        SearchSelection selection;
        selection.setModel(&rows);
        selection.setQuery(QStringLiteral("k"));
        rows.rebuild({app("a"), app("b")});
        selection.choose(5);
        QCOMPARE(selection.currentRow(), 0);
        QVERIFY(selection.keyAt(5).isEmpty());
        QCOMPARE(selection.keyAt(1), QStringLiteral("app:b"));
    }
};

QTEST_GUILESS_MAIN(TestSearchSelection)

#include "test_searchselection.moc"
