/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "menu/categoryrowsmodel.h"

#include "apps/appmodel.h"
#include "menu/categorylayout.h"

#include <algorithm>

namespace CategoryRows
{
QList<Row> build(const QList<QList<GroupShape>> &sections, int columns)
{
    const int perRow = std::max(columns, 1);
    QList<Row> rows;
    int flatIndex = 0;
    for (int section = 0; section < sections.size(); ++section) {
        rows.append({Kind::Header, section, 0, 0, 0, flatIndex});
        const QList<GroupShape> &groups = sections.at(section);
        for (int group = 0; group < groups.size(); ++group) {
            const GroupShape &shape = groups.at(group);
            if (shape.titled) {
                rows.append({Kind::Subheader, section, group, 0, 0, flatIndex});
            }
            for (int first = 0; first < shape.size; first += perRow) {
                rows.append({Kind::Items, section, group, first, std::min(perRow, shape.size - first), flatIndex + first});
            }
            flatIndex += shape.size;
        }
    }
    return rows;
}

int verticalTarget(const QList<Row> &rows, int flatIndex, bool down)
{
    int current = -1;
    for (int i = 0; i < rows.size(); ++i) {
        const Row &row = rows.at(i);
        if (row.kind == Kind::Items && flatIndex >= row.flatIndex && flatIndex < row.flatIndex + row.count) {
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
        if (row.kind == Kind::Items && row.count > 0) {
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
    const bool hasGroup = row.kind != CategoryRows::Kind::Header;
    const GroupData *group = hasGroup ? &m_groups.at(m_sectionGroups.at(row.section) + row.group) : nullptr;
    switch (role) {
    case IsHeaderRole:
        return row.kind == CategoryRows::Kind::Header;
    case IsSubheaderRole:
        return row.kind == CategoryRows::Kind::Subheader;
    case CategoryRole:
        return m_categories.at(row.section);
    case TitleRole:
        return group ? group->title : QString();
    case FolderRole:
        return group ? group->folder : QString();
    case SectionRole:
        return row.section;
    case FirstIndexRole:
        return row.flatIndex;
    case CellsRole:
        return row.count;
    default:
        return {};
    }
}

QHash<int, QByteArray> CategoryRowsModel::roleNames() const
{
    return {
        {IsHeaderRole, QByteArrayLiteral("isHeader")},
        {IsSubheaderRole, QByteArrayLiteral("isSubheader")},
        {CategoryRole, QByteArrayLiteral("category")},
        {TitleRole, QByteArrayLiteral("title")},
        {FolderRole, QByteArrayLiteral("folder")},
        {SectionRole, QByteArrayLiteral("section")},
        {FirstIndexRole, QByteArrayLiteral("firstIndex")},
        {CellsRole, QByteArrayLiteral("cells")},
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

void CategoryRowsModel::setMenu(const QStringList &categories, const QList<MenuTree::RawFolder> &folders)
{
    m_menuCategories = categories;
    m_menuFolders = folders;
    m_folderNames.clear();
    for (const MenuTree::RawFolder &folder : folders) {
        m_folderNames.insert(folder.relPath, folder.name);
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

int CategoryRowsModel::itemCount() const
{
    return m_itemCount;
}

int CategoryRowsModel::groupAt(int flatIndex) const
{
    if (flatIndex < 0 || flatIndex >= m_itemCount) {
        return -1;
    }
    // The last group starting at or before flatIndex holds it.
    const auto next = std::upper_bound(m_groupStarts.cbegin(), m_groupStarts.cend(), flatIndex);
    return int(std::distance(m_groupStarts.cbegin(), next)) - 1;
}

AppFields::Item CategoryRowsModel::appAt(int flatIndex) const
{
    const int group = groupAt(flatIndex);
    return group < 0 ? AppFields::Item() : m_groups.at(group).items.at(flatIndex - m_groupStarts.at(group));
}

QString CategoryRowsModel::folderAt(int flatIndex) const
{
    const int group = groupAt(flatIndex);
    return group < 0 ? QString() : m_groups.at(group).folder;
}

QString CategoryRowsModel::storageIdAt(int flatIndex) const
{
    return appAt(flatIndex).storageId;
}

int CategoryRowsModel::proxyIndexAt(int flatIndex) const
{
    return appAt(flatIndex).proxyIndex;
}

int CategoryRowsModel::verticalTarget(int flatIndex, bool down) const
{
    return CategoryRows::verticalTarget(m_rows, flatIndex, down);
}

int CategoryRowsModel::rowForFlatIndex(int flatIndex) const
{
    for (int i = 0; i < m_rows.size(); ++i) {
        const CategoryRows::Row &row = m_rows.at(i);
        if (row.kind == CategoryRows::Kind::Items && flatIndex >= row.flatIndex && flatIndex < row.flatIndex + row.count) {
            return i;
        }
    }
    return -1;
}

int CategoryRowsModel::firstAppOfRow(int row) const
{
    if (row < 0 || row >= m_rows.size() || m_rows.at(row).kind != CategoryRows::Kind::Items) {
        return -1;
    }
    return m_rows.at(row).flatIndex;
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

QString CategoryRowsModel::categoryAt(int row) const
{
    return row >= 0 && row < m_rows.size() ? m_categories.at(m_rows.at(row).section) : QString();
}

int CategoryRowsModel::flatIndexOfCategory(const QString &category) const
{
    const int section = m_categories.indexOf(category);
    return section < 0 ? -1 : m_groupStarts.at(m_sectionGroups.at(section));
}

void CategoryRowsModel::refresh()
{
    m_refreshTimer.stop();
    // Not under a drag: its rows stay; after it.
    if (m_dragging) {
        m_refreshWaiting = true;
        return;
    }
    if (!m_active || !m_source) {
        setGroups({}, {});
        return;
    }
    // The source's rows, each with what the grouping reads.
    QList<CategoryLayout::App> apps;
    QList<AppFields::Item> items;
    const int count = m_source->rowCount();
    apps.reserve(count);
    items.reserve(count);
    for (int row = 0; row < count; ++row) {
        const QModelIndex index = m_source->index(row, 0);
        apps.append({index.data(AppModel::CategoriesRole).toStringList(),
                     index.data(AppModel::FoldersRole).toStringList(),
                     index.data(AppModel::MenuPositionsRole).value<QList<int>>()});
        items.append(AppFields::Item::at(index));
    }

    QStringList categories;
    QList<GroupData> groups;
    const QList<CategoryLayout::Section> sections = CategoryLayout::sections(apps, m_menuCategories, m_menuFolders);
    for (int section = 0; section < sections.size(); ++section) {
        categories.append(sections.at(section).category);
        for (const CategoryLayout::Group &group : sections.at(section).groups) {
            QList<AppFields::Item> groupItems;
            groupItems.reserve(group.apps.size());
            for (const int app : group.apps) {
                groupItems.append(items.at(app));
            }
            groups.append({section, group.folder, m_folderNames.value(group.folder), groupItems});
        }
    }
    setGroups(std::move(categories), std::move(groups));
}

void CategoryRowsModel::setGroups(QStringList categories, QList<GroupData> groups)
{
    // The same grouping: nothing to reset. Every source dataChanged (an icon
    // or a count of one app) regrouped and reset the whole category sections
    // (review 2026-12-14, A6-MI).
    if (categories == m_categories && groups == m_groups) {
        return;
    }
    m_categories = std::move(categories);
    m_groups = std::move(groups);
    layoutGroups();
    Q_EMIT sectionsChanged();
}

void CategoryRowsModel::layoutGroups()
{
    m_sectionGroups.clear();
    m_groupStarts.clear();
    m_itemCount = 0;
    for (int i = 0; i < m_groups.size(); ++i) {
        while (m_sectionGroups.size() <= m_groups.at(i).section) {
            m_sectionGroups.append(i);
        }
        m_groupStarts.append(m_itemCount);
        m_itemCount += m_groups.at(i).items.size();
    }
    rebuildRows();
    ++m_revision;
    Q_EMIT revisionChanged();
}

void CategoryRowsModel::rebuildRows()
{
    QList<QList<CategoryRows::GroupShape>> sections(m_categories.size());
    for (const GroupData &group : std::as_const(m_groups)) {
        sections[group.section].append({int(group.items.size()), !group.folder.isEmpty()});
    }
    applyRows(CategoryRows::build(sections, m_columns));
}

void CategoryRowsModel::applyRows(QList<CategoryRows::Row> rows)
{
    const qsizetype before = m_rows.size();
    const qsizetype after = rows.size();
    qsizetype head = 0;
    while (head < before && head < after && m_rows.at(head) == rows.at(head)) {
        ++head;
    }
    qsizetype tail = 0;
    while (tail < before - head && tail < after - head && m_rows.at(before - 1 - tail) == rows.at(after - 1 - tail)) {
        ++tail;
    }
    // Between them: as many changed in place as both have, the rest gone or
    // new at their end.
    const qsizetype oldMiddle = before - head - tail;
    const qsizetype newMiddle = after - head - tail;
    if (oldMiddle > newMiddle) {
        beginRemoveRows({}, int(head + newMiddle), int(head + oldMiddle - 1));
        m_rows = std::move(rows);
        endRemoveRows();
    } else if (newMiddle > oldMiddle) {
        beginInsertRows({}, int(head + oldMiddle), int(head + newMiddle - 1));
        m_rows = std::move(rows);
        endInsertRows();
    } else {
        m_rows = std::move(rows);
    }
    // A row the same in shape may hold another group's (its title, its
    // folder): every row says so; the views keep their delegates.
    if (!m_rows.isEmpty()) {
        Q_EMIT dataChanged(index(0), index(int(m_rows.size()) - 1));
    }
}

int CategoryRowsModel::revision() const
{
    return m_revision;
}

bool CategoryRowsModel::isDragging() const
{
    return m_dragging;
}

bool CategoryRowsModel::beginDrag(int flatIndex)
{
    const int group = groupAt(flatIndex);
    if (m_dragging || group < 0) {
        return false;
    }
    m_dragBase = m_groups;
    m_dragItem = appAt(flatIndex);
    m_dragFromGroup = group;
    m_dragGroup = group;
    m_dragOffset = flatIndex - m_groupStarts.at(group);
    m_dragging = true;
    Q_EMIT draggingChanged();
    return true;
}

void CategoryRowsModel::dragTo(int row, int column)
{
    if (!m_dragging || row < 0 || row >= m_rows.size()) {
        return;
    }
    const CategoryRows::Row &over = m_rows.at(row);
    // A header: its section's first group; else the row's own.
    const int group = m_sectionGroups.at(over.section) + (over.kind == CategoryRows::Kind::Header ? 0 : over.group);
    if (group >= m_groups.size()) {
        return;
    }
    int offset = over.kind == CategoryRows::Kind::Items ? over.first + std::clamp(column, 0, over.count) : 0;
    // Further on in its own group: the items after it moved up one, so it
    // takes the place of the one it is over.
    if (group == m_dragGroup && offset > m_dragOffset) {
        offset = std::min<int>(offset, int(m_groups.at(group).items.size()) - 1);
    }
    if (group == m_dragGroup && offset == m_dragOffset) {
        return;
    }
    m_groups[m_dragGroup].items.removeAt(m_dragOffset);
    offset = std::clamp(offset, 0, int(m_groups.at(group).items.size()));
    m_groups[group].items.insert(offset, m_dragItem);
    m_dragGroup = group;
    m_dragOffset = offset;
    layoutGroups();
}

int CategoryRowsModel::dragIndex() const
{
    return m_dragging ? m_groupStarts.at(m_dragGroup) + m_dragOffset : -1;
}

QVariantMap CategoryRowsModel::dragResult() const
{
    if (!m_dragging) {
        return {};
    }
    const GroupData &from = m_dragBase.at(m_dragFromGroup);
    const GroupData &to = m_groups.at(m_dragGroup);
    QStringList order;
    for (const AppFields::Item &item : to.items) {
        order << item.storageId;
    }
    return {{QStringLiteral("storageId"), m_dragItem.storageId},
            {QStringLiteral("fromCategory"), m_categories.value(from.section)},
            {QStringLiteral("fromFolder"), from.folder},
            {QStringLiteral("toCategory"), m_categories.value(to.section)},
            {QStringLiteral("toFolder"), to.folder},
            {QStringLiteral("order"), order},
            {QStringLiteral("moved"), m_groups != m_dragBase}};
}

void CategoryRowsModel::commitDrag()
{
    if (!m_dragging) {
        return;
    }
    m_dragging = false;
    m_dragBase.clear();
    Q_EMIT draggingChanged();
    // What is shown stays; the source, edited from it, comes back the same.
    if (std::exchange(m_refreshWaiting, false)) {
        m_refreshTimer.start();
    }
}

void CategoryRowsModel::cancelDrag()
{
    if (!m_dragging) {
        return;
    }
    // Laid out back while still dragging: the view slides the apps home,
    // as it slid them away.
    m_groups = std::move(m_dragBase);
    m_dragBase.clear();
    layoutGroups();
    m_dragging = false;
    Q_EMIT draggingChanged();
    if (std::exchange(m_refreshWaiting, false)) {
        m_refreshTimer.start();
    }
}
