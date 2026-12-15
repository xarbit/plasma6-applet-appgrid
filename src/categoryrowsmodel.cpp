/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "categoryrowsmodel.h"

#include "appfiltermodel.h"
#include "appmodel.h"
#include "categorylayout.h"
#include "categoryqueries.h"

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
    case ItemsRole:
        return row.kind == CategoryRows::Kind::Items ? group->items.mid(row.first, row.count) : QVariantList();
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
        {ItemsRole, QByteArrayLiteral("items")},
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

void CategoryRowsModel::setMenuFolders(const QList<MenuTree::RawFolder> &folders)
{
    m_menuFolders = folders;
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

int CategoryRowsModel::subfolders() const
{
    return m_subfolders;
}

void CategoryRowsModel::setSubfolders(int mode)
{
    mode = std::clamp(mode, int(CategoryLayout::Subfolders::Flat), int(CategoryLayout::Subfolders::Folders));
    if (mode == m_subfolders) {
        return;
    }
    m_subfolders = mode;
    refresh();
    Q_EMIT subfoldersChanged();
}

int CategoryRowsModel::itemCount() const
{
    return m_itemCount;
}

QString CategoryRowsModel::storageIdAt(int flatIndex) const
{
    return itemAt(flatIndex).value(QStringLiteral("storageId")).toString();
}

int CategoryRowsModel::proxyIndexAt(int flatIndex) const
{
    return itemAt(flatIndex).value(QStringLiteral("proxyIndex"), -1).toInt();
}

QString CategoryRowsModel::folderAt(int flatIndex) const
{
    return itemAt(flatIndex).value(QStringLiteral("folder")).toString();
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
    return section < 0 ? -1 : m_groupStarts.at(m_sectionGroups.at(section));
}

void CategoryRowsModel::refresh()
{
    m_refreshTimer.stop();
    if (!m_active || !m_source) {
        setGroups({}, {});
        return;
    }
    // The launcher's categories (the menu's order), or the one a category
    // tab filters on.
    QStringList order;
    if (const auto *filter = qobject_cast<const AppFilterModel *>(m_source.data())) {
        order = filter->filterCategory().isEmpty() ? filter->categories() : QStringList{filter->filterCategory()};
    }
    // The source's rows, in its (the sort's) order.
    QList<CategoryLayout::App> apps;
    QVariantList maps;
    const int count = m_source->rowCount();
    apps.reserve(count);
    maps.reserve(count);
    for (int row = 0; row < count; ++row) {
        const QModelIndex index = m_source->index(row, 0);
        apps.append({index.data(AppModel::CategoriesRole).toStringList(), index.data(AppModel::FoldersRole).toStringList()});
        QVariantMap map = CategoryQueries::appDataMap(index);
        map[QStringLiteral("proxyIndex")] = row;
        maps.append(map);
    }

    QStringList categories;
    QList<GroupData> groups;
    const auto mode = CategoryLayout::Subfolders(m_subfolders);
    const QList<CategoryLayout::Section> sections = CategoryLayout::sections(apps, order, m_menuFolders, mode);
    for (int section = 0; section < sections.size(); ++section) {
        categories.append(sections.at(section).category);
        for (const CategoryLayout::Group &group : sections.at(section).groups) {
            QVariantList items;
            items.reserve(group.items.size());
            for (const CategoryLayout::Item &item : group.items) {
                items.append(item.app >= 0 ? maps.at(item.app) : QVariant(folderTile(item.folder, item.members, maps)));
            }
            const auto folder = std::find_if(m_menuFolders.cbegin(), m_menuFolders.cend(), [&group](const MenuTree::RawFolder &f) {
                return f.relPath == group.folder;
            });
            groups.append({section, group.folder, folder != m_menuFolders.cend() ? folder->name : QString(), items});
        }
    }
    setGroups(std::move(categories), std::move(groups));
}

QVariantMap CategoryRowsModel::folderTile(const QString &folder, const QList<int> &members, const QVariantList &apps) const
{
    // What the tile shows: the folder's name and icon, how many apps it
    // holds, and the first four's icons for its preview.
    constexpr int kPreview = 4;
    QStringList preview;
    for (const int member : members) {
        if (preview.size() == kPreview) {
            break;
        }
        preview.append(apps.at(member).toMap().value(QStringLiteral("iconName")).toString());
    }
    const auto it = std::find_if(m_menuFolders.cbegin(), m_menuFolders.cend(), [&folder](const MenuTree::RawFolder &f) {
        return f.relPath == folder;
    });
    return {
        {QStringLiteral("isFolder"), true},
        {QStringLiteral("folder"), folder},
        {QStringLiteral("name"), it != m_menuFolders.cend() ? it->name : folder},
        {QStringLiteral("iconName"), it != m_menuFolders.cend() && !it->icon.isEmpty() ? it->icon : QStringLiteral("folder")},
        {QStringLiteral("count"), int(members.size())},
        {QStringLiteral("preview"), preview},
    };
}

void CategoryRowsModel::setGroups(QStringList categories, QList<GroupData> groups)
{
    // The same grouping: nothing to reset. Every source dataChanged (an icon
    // or a count of one app) regrouped and reset the whole By Category view
    // (review 2026-12-14, A6-MI).
    if (categories == m_categories && groups == m_groups) {
        return;
    }
    m_categories = std::move(categories);
    m_groups = std::move(groups);
    m_sectionGroups.clear();
    m_groupStarts.clear();
    m_itemCount = 0;
    for (int i = 0; i < m_groups.size(); ++i) {
        if (m_sectionGroups.size() <= m_groups.at(i).section) {
            m_sectionGroups.append(i);
        }
        m_groupStarts.append(m_itemCount);
        m_itemCount += m_groups.at(i).items.size();
    }
    rebuildRows();
    Q_EMIT sectionsChanged();
}

void CategoryRowsModel::rebuildRows()
{
    QList<QList<CategoryRows::GroupShape>> sections(m_categories.size());
    for (const GroupData &group : std::as_const(m_groups)) {
        sections[group.section].append({int(group.items.size()), !group.folder.isEmpty()});
    }
    beginResetModel();
    m_rows = CategoryRows::build(sections, m_columns);
    endResetModel();
}

QVariantMap CategoryRowsModel::itemAt(int flatIndex) const
{
    if (flatIndex < 0 || flatIndex >= m_itemCount) {
        return {};
    }
    // The last group starting at or before flatIndex holds it.
    const auto next = std::upper_bound(m_groupStarts.cbegin(), m_groupStarts.cend(), flatIndex);
    const int group = int(std::distance(m_groupStarts.cbegin(), next)) - 1;
    return m_groups.at(group).items.at(flatIndex - m_groupStarts.at(group)).toMap();
}
