/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include <QAbstractItemModel>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QtQmlIntegration/qqmlintegration.h>

/**
 * The selected row of the search results, held in one place: the list
 * shows it (its currentIndex is bound to currentRow) and never moves it
 * itself; the user's moves - keys, pointer, star - go through choose().
 *
 * The rules, which the list once worked out from its own count changes,
 * polish order and the index the view kept (QA 2026-12-14, QA2, QA12):
 * - A new query selects the top row once its rows arrive (restarted()).
 * - A rebuild for the same query keeps the result the user chose, found by
 *   its identity (an app's storage id, a runner result's category, name and
 *   subtext), wherever it now ranks. A row the list took by itself (the top
 *   pick) is not followed: it stays the top.
 * - A list that shrinks under the selection keeps it within range.
 * Works on any list model with those roles: the search model, a test's.
 * (Review 2026-12-14 second round, R1-DS (F1).)
 */
class SearchSelection : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QAbstractItemModel *model READ model WRITE setModel NOTIFY modelChanged)
    Q_PROPERTY(QString query READ query WRITE setQuery NOTIFY queryChanged)
    Q_PROPERTY(int currentRow READ currentRow NOTIFY currentRowChanged)

public:
    explicit SearchSelection(QObject *parent = nullptr);

    [[nodiscard]] QAbstractItemModel *model() const
    {
        return m_model.data();
    }
    void setModel(QAbstractItemModel *newModel);
    [[nodiscard]] QString query() const
    {
        return m_query;
    }
    /** The search the rows answer; a change selects the top row once the
     *  new rows come. Compared without outer whitespace (SearchText). */
    void setQuery(const QString &newQuery);
    [[nodiscard]] int currentRow() const
    {
        return m_currentRow;
    }

    /** The user selects @p row: kept on that result as the list rebuilds. */
    Q_INVOKABLE void choose(int row);
    /** Back to the top row, as when the list opens: no choice. */
    Q_INVOKABLE void selectTop();
    /** Which result @p row is: "app:" and its storage id, or "run:" and its
     *  category, name and subtext; "" out of range. */
    [[nodiscard]] Q_INVOKABLE QString keyAt(int row) const;

Q_SIGNALS:
    void modelChanged();
    void queryChanged();
    void currentRowChanged();
    /** A new query selected the top row. */
    void restarted();

private:
    void rowsChanged();
    void aboutToReset();
    void afterReset();
    // Always announced: the list's own index may have moved under the
    // binding (a reset) though the row did not.
    void setCurrentRow(int row);
    [[nodiscard]] int rowCount() const;
    [[nodiscard]] QString text(int row, int role) const;

    QPointer<QAbstractItemModel> m_model;
    // The identity roles' ids, looked up once per model: roleNames() builds
    // its hash on every call (review 2026-12-14 second round, B8-GLM).
    int m_resultTypeRole = -1;
    int m_storageIdRole = -1;
    int m_categoryRole = -1;
    int m_nameRole = -1;
    int m_subtextRole = -1;
    QString m_query;
    // The query whose rows the selection last snapped to the top for.
    QString m_snappedQuery;
    int m_currentRow = -1;
    // The result the user chose, and for which query; followed across a
    // rebuild only while it is a choice.
    QString m_chosenKey;
    QString m_chosenQuery;
    bool m_chosen = false;
    QString m_keyBeforeReset;
};
