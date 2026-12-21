/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "search/searchselection.h"

SearchSelection::SearchSelection(QObject *parent)
    : QObject(parent)
{
}

void SearchSelection::setModel(QAbstractItemModel *newModel)
{
    if (m_model == newModel) {
        return;
    }
    if (m_model) {
        disconnect(m_model, nullptr, this, nullptr);
    }
    m_model = newModel;
    const QHash<int, QByteArray> roles = m_model ? m_model->roleNames() : QHash<int, QByteArray>();
    m_resultTypeRole = roles.key(QByteArrayLiteral("resultType"), -1);
    m_storageIdRole = roles.key(QByteArrayLiteral("storageId"), -1);
    m_categoryRole = roles.key(QByteArrayLiteral("category"), -1);
    m_nameRole = roles.key(QByteArrayLiteral("name"), -1);
    m_subtextRole = roles.key(QByteArrayLiteral("subtext"), -1);
    if (m_model) {
        connect(m_model, &QAbstractItemModel::modelAboutToBeReset, this, &SearchSelection::aboutToReset);
        connect(m_model, &QAbstractItemModel::modelReset, this, &SearchSelection::afterReset);
        connect(m_model, &QAbstractItemModel::rowsInserted, this, &SearchSelection::rowsChanged);
        connect(m_model, &QAbstractItemModel::rowsRemoved, this, &SearchSelection::rowsChanged);
    }
    Q_EMIT modelChanged();
    rowsChanged();
}

void SearchSelection::setQuery(const QString &newQuery)
{
    const QString normalized = newQuery.trimmed();
    if (m_query == normalized) {
        return;
    }
    m_query = normalized;
    Q_EMIT queryChanged();
    // Blank is no search: nothing is selected, and the next query snaps.
    if (m_query.isEmpty()) {
        m_snappedQuery.clear();
        m_chosen = false;
        setCurrentRow(-1);
    }
}

void SearchSelection::choose(int row)
{
    if (row < 0 || row >= rowCount()) {
        return;
    }
    setCurrentRow(row);
    m_chosenKey = keyAt(row);
    m_chosenQuery = m_query;
    m_chosen = !m_chosenKey.isEmpty();
}

void SearchSelection::selectTop()
{
    m_chosen = false;
    setCurrentRow(rowCount() > 0 && !m_query.isEmpty() ? 0 : -1);
}

QString SearchSelection::keyAt(int row) const
{
    if (row < 0 || row >= rowCount()) {
        return {};
    }
    // By what the row is: a runner's result that names an app's .desktop file
    // has a storage id too, and two of one app (its actions) are two results
    // (review 2026-12-21, B1).
    const QString storageId = text(row, m_storageIdRole);
    if (!storageId.isEmpty() && text(row, m_resultTypeRole) != QLatin1String("runner")) {
        return QStringLiteral("app:") + storageId;
    }
    return QStringLiteral("run:") + text(row, m_categoryRole) + QLatin1Char('\n') + text(row, m_nameRole) + QLatin1Char('\n') + text(row, m_subtextRole);
}

void SearchSelection::aboutToReset()
{
    m_keyBeforeReset = m_chosen ? m_chosenKey : QString();
}

void SearchSelection::afterReset()
{
    // The chosen result, for the same query: found again wherever it ranks.
    if (m_chosen && !m_keyBeforeReset.isEmpty() && m_query == m_chosenQuery) {
        for (int row = 0, rows = rowCount(); row < rows; ++row) {
            if (keyAt(row) == m_keyBeforeReset) {
                setCurrentRow(row);
                return;
            }
        }
    }
    // Gone, never chosen, or another query: the rows' own rule.
    m_chosen = false;
    rowsChanged();
}

void SearchSelection::rowsChanged()
{
    const int rows = rowCount();
    if (m_query.isEmpty() || rows <= 0) {
        setCurrentRow(-1);
        return;
    }
    if (m_query != m_snappedQuery) {
        m_snappedQuery = m_query;
        m_chosen = false;
        setCurrentRow(0);
        Q_EMIT restarted();
        return;
    }
    setCurrentRow(m_currentRow < 0 ? 0 : qMin(m_currentRow, rows - 1));
}

void SearchSelection::setCurrentRow(int row)
{
    m_currentRow = row;
    Q_EMIT currentRowChanged();
}

int SearchSelection::rowCount() const
{
    return m_model ? m_model->rowCount() : 0;
}

QString SearchSelection::text(int row, int role) const
{
    return role < 0 ? QString() : m_model->index(row, 0).data(role).toString();
}
