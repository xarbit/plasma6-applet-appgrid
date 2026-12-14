/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "categoryrowsmodel.h"

#include "appfiltermodel.h"
#include "categoryqueries.h"

#include <QVariantMap>

#include <algorithm>

namespace CategoryRows
{
QList<Row> build(const QList<int> &sectionSizes, int columns)
{
    const int perRow = std::max(columns, 1);
    QList<Row> rows;
    int flatIndex = 0;
    for (int section = 0; section < sectionSizes.size(); ++section) {
        const int size = sectionSizes.at(section);
        rows.append({Kind::Header, section, 0, 0, flatIndex});
        for (int first = 0; first < size; first += perRow) {
            rows.append({Kind::Apps, section, first, std::min(perRow, size - first), flatIndex + first});
        }
        flatIndex += size;
    }
    return rows;
}

int verticalTarget(const QList<Row> &rows, int flatIndex, bool down)
{
    int current = -1;
    for (int i = 0; i < rows.size(); ++i) {
        const Row &row = rows.at(i);
        if (row.kind == Kind::Apps && flatIndex >= row.flatIndex && flatIndex < row.flatIndex + row.count) {
            current = i;
            break;
        }
    }
    if (current < 0) {
        return down ? flatIndex : -1;
    }
    const int column = flatIndex - rows.at(current).flatIndex;
    const int step = down ? 1 : -1;
    for (int i = current + step; i >= 0 && i < rows.size(); i += step) {
        const Row &row = rows.at(i);
        if (row.kind == Kind::Apps && row.count > 0) {
            return row.flatIndex + std::min(column, row.count - 1);
        }
    }
    return down ? flatIndex : -1;
}
}

CategoryRowsModel::CategoryRowsModel(QObject *parent)
    : QAbstractListModel(parent)
{
    // One source change arrives as a burst of row signals; group once after it.
    m_refreshTimer.setSingleShot(true);
    m_refreshTimer.setInterval(0);
    connect(&m_refreshTimer, &QTimer::timeout, this, &CategoryRowsModel::refresh);
}

int CategoryRowsModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_rows.size();
}

QVariant CategoryRowsModel::data(const QModelIndex &index, int role) const
{
    if (!checkIndex(index, CheckIndexOption::IndexIsValid)) {
        return {};
    }
    const CategoryRows::Row &row = m_rows.at(index.row());
    switch (role) {
    case IsHeaderRole:
        return row.kind == CategoryRows::Kind::Header;
    case CategoryRole:
        return m_categories.at(row.section);
    case SectionRole:
        return row.section;
    case FirstIndexRole:
        return row.flatIndex;
    case AppsRole:
        return m_apps.at(row.section).mid(row.first, row.count);
    default:
        return {};
    }
}

QHash<int, QByteArray> CategoryRowsModel::roleNames() const
{
    return {
        {IsHeaderRole, QByteArrayLiteral("isHeader")},
        {CategoryRole, QByteArrayLiteral("category")},
        {SectionRole, QByteArrayLiteral("section")},
        {FirstIndexRole, QByteArrayLiteral("firstIndex")},
        {AppsRole, QByteArrayLiteral("apps")},
    };
}

void CategoryRowsModel::setSourceModel(QAbstractItemModel *source)
{
    if (m_source) {
        disconnect(m_source, nullptr, this, nullptr);
    }
    m_source = source;
    if (source) {
        const auto schedule = [this]() {
            if (m_active) {
                m_refreshTimer.start();
            }
        };
        connect(source, &QAbstractItemModel::modelReset, this, schedule);
        connect(source, &QAbstractItemModel::layoutChanged, this, schedule);
        connect(source, &QAbstractItemModel::rowsInserted, this, schedule);
        connect(source, &QAbstractItemModel::rowsRemoved, this, schedule);
        connect(source, &QAbstractItemModel::dataChanged, this, schedule);
    }
    refresh();
}

bool CategoryRowsModel::isActive() const
{
    return m_active;
}

void CategoryRowsModel::setActive(bool active)
{
    if (active == m_active) {
        return;
    }
    m_active = active;
    // Group right away, so a view that just became visible starts with rows.
    refresh();
    Q_EMIT activeChanged();
}

int CategoryRowsModel::columns() const
{
    return m_columns;
}

void CategoryRowsModel::setColumns(int count)
{
    count = std::max(count, 1);
    if (count == m_columns) {
        return;
    }
    m_columns = count;
    rebuildRows();
    Q_EMIT columnsChanged();
}

int CategoryRowsModel::appCount() const
{
    return m_appCount;
}

QString CategoryRowsModel::storageIdAt(int flatIndex) const
{
    return appAt(flatIndex).value(QStringLiteral("storageId")).toString();
}

int CategoryRowsModel::proxyIndexAt(int flatIndex) const
{
    return appAt(flatIndex).value(QStringLiteral("proxyIndex"), -1).toInt();
}

int CategoryRowsModel::verticalTarget(int flatIndex, bool down) const
{
    return CategoryRows::verticalTarget(m_rows, flatIndex, down);
}

int CategoryRowsModel::rowForFlatIndex(int flatIndex) const
{
    for (int i = 0; i < m_rows.size(); ++i) {
        const CategoryRows::Row &row = m_rows.at(i);
        if (row.kind == CategoryRows::Kind::Apps && flatIndex >= row.flatIndex && flatIndex < row.flatIndex + row.count) {
            return i;
        }
    }
    return -1;
}

int CategoryRowsModel::rowForCategory(const QString &category) const
{
    const int section = m_categories.indexOf(category);
    if (section < 0) {
        return -1;
    }
    for (int i = 0; i < m_rows.size(); ++i) {
        if (m_rows.at(i).kind == CategoryRows::Kind::Header && m_rows.at(i).section == section) {
            return i;
        }
    }
    return -1;
}

int CategoryRowsModel::flatIndexOfCategory(const QString &category) const
{
    const int section = m_categories.indexOf(category);
    return section < 0 ? -1 : m_sectionStarts.at(section);
}

void CategoryRowsModel::refresh()
{
    m_refreshTimer.stop();
    // Sections in the launcher's category order (the menu's in system mode).
    const auto *filter = qobject_cast<const AppFilterModel *>(m_source.data());
    const QStringList order = filter ? filter->categories() : QStringList();
    setSections(m_active && m_source ? CategoryQueries::groupByCategory(m_source, order) : QVariantList());
}

void CategoryRowsModel::setSections(const QVariantList &sections)
{
    QStringList categories;
    QList<QVariantList> apps;
    for (const QVariant &section : sections) {
        const QVariantMap map = section.toMap();
        categories.append(map.value(QStringLiteral("category")).toString());
        apps.append(map.value(QStringLiteral("apps")).toList());
    }
    // The same grouping: nothing to reset. Every source dataChanged (an icon
    // or a count of one app) regrouped and reset the whole By Category view
    // (review 2026-12-14, A6-MI).
    if (categories == m_categories && apps == m_apps) {
        return;
    }
    m_categories = std::move(categories);
    m_apps = std::move(apps);
    m_sectionStarts.clear();
    m_appCount = 0;
    for (const QVariantList &section : std::as_const(m_apps)) {
        m_sectionStarts.append(m_appCount);
        m_appCount += section.size();
    }
    rebuildRows();
    Q_EMIT sectionsChanged();
}

void CategoryRowsModel::rebuildRows()
{
    QList<int> sizes;
    sizes.reserve(m_apps.size());
    for (const QVariantList &apps : std::as_const(m_apps)) {
        sizes.append(apps.size());
    }
    beginResetModel();
    m_rows = CategoryRows::build(sizes, m_columns);
    endResetModel();
}

QVariantMap CategoryRowsModel::appAt(int flatIndex) const
{
    if (flatIndex < 0 || flatIndex >= m_appCount) {
        return {};
    }
    // The last section starting at or before flatIndex holds it.
    const auto next = std::upper_bound(m_sectionStarts.cbegin(), m_sectionStarts.cend(), flatIndex);
    const int section = int(std::distance(m_sectionStarts.cbegin(), next)) - 1;
    return m_apps.at(section).at(flatIndex - m_sectionStarts.at(section)).toMap();
}
