/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "apps/abstractgroupedmodel.h"

#include "favorites/documentinfo.h"

#include "apps/appurl.h"

#include <KSycoca>

namespace
{
// The folder preview shows a 2x2 grid of member icons.
constexpr int kPreviewIcons = 4;
}

AbstractGroupedModel::AbstractGroupedModel(QObject *parent)
    : QAbstractListModel(parent)
{
    connect(KSycoca::self(), &KSycoca::databaseChanged, this, &AbstractGroupedModel::dropResolved);
    // A document favourite's file, learnt or changed (DocumentInfo).
    connect(DocumentInfo::instance(), &DocumentInfo::changed, this, &AbstractGroupedModel::dropResolved);
}

QStringList AbstractGroupedModel::memberIcons(const QStringList &members) const
{
    QStringList icons;
    for (const QString &sid : members) {
        if (icons.size() == kPreviewIcons) {
            break;
        }
        icons.append(m_resolved.fields(AppUrl::toFavoriteId(sid)).icon);
    }
    return icons;
}

void AbstractGroupedModel::dropResolved()
{
    m_resolved.clear();
    if (!m_rows.isEmpty()) {
        Q_EMIT dataChanged(index(0), index(int(m_rows.size()) - 1));
    }
}

int AbstractGroupedModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_rows.size();
}

QVariant AbstractGroupedModel::data(const QModelIndex &index, int role) const
{
    if (index.row() < 0 || index.row() >= m_rows.size()) {
        return {};
    }
    const Row &row = m_rows.at(index.row());
    switch (role) {
    case EntryTypeRole:
        return row.type;
    case FavoriteIdRole:
        return row.favoriteId;
    case FolderIdRole:
        return row.folderId;
    case Qt::DisplayRole:
        return row.name;
    case MemberIconsRole:
        return row.type == Folder ? memberIcons(row.members) : QStringList();
    case StorageIdRole:
        return row.type == App ? AppUrl::stripScheme(row.favoriteId) : QString();
    default:
        break;
    }
    if (row.type != App) {
        return {};
    }
    return AppFields::value(m_resolved.fields(row.favoriteId), AppUrl::stripScheme(row.favoriteId), role);
}

QHash<int, QByteArray> AbstractGroupedModel::roleNames() const
{
    const QHash<int, QByteArray> all = AppFields::roleNames();
    QHash<int, QByteArray> roles{
        {EntryTypeRole, "entryType"},
        {FavoriteIdRole, "favoriteId"},
        {FolderIdRole, "folderId"},
        {Qt::DisplayRole, "display"},
        {MemberIconsRole, "memberIcons"},
    };
    for (const int role : {NameRole, IconNameRole, GenericNameRole, CommentRole, DesktopFileRole, StorageIdRole, InstallSourceRole}) {
        roles.insert(role, all.value(role));
    }
    return roles;
}

QStringList AbstractGroupedModel::folderMembers(const QString &folderId) const
{
    for (const Row &row : m_rows) {
        if (row.type == Folder && row.folderId == folderId) {
            return row.members;
        }
    }
    return {};
}

QString AbstractGroupedModel::folderName(const QString &folderId) const
{
    for (const Row &row : m_rows) {
        if (row.type == Folder && row.folderId == folderId) {
            return row.name;
        }
    }
    return {};
}

bool AbstractGroupedModel::beginDrag(int /*row*/)
{
    return false;
}

void AbstractGroupedModel::dragTo(int /*row*/)
{
}

int AbstractGroupedModel::dragRow() const
{
    return -1;
}

void AbstractGroupedModel::commitDrag()
{
}

void AbstractGroupedModel::cancelDrag()
{
}

bool AbstractGroupedModel::moveEntry(int /*fromRow*/, int /*toRow*/)
{
    return false;
}

void AbstractGroupedModel::addToFolder(const QString & /*folderId*/, const QString & /*sid*/)
{
}

QString AbstractGroupedModel::createFolderFromMembers(const QStringList & /*sids*/, const QString & /*name*/)
{
    return {};
}

bool AbstractGroupedModel::acceptsApps(const QString & /*folderId*/) const
{
    return true;
}

bool AbstractGroupedModel::moveFolderInto(const QString & /*folderId*/, const QString & /*intoFolderId*/)
{
    return false;
}

QString AbstractGroupedModel::folderOfMember(const QString &sid) const
{
    for (const Row &row : m_rows) {
        if (row.type == Folder && row.members.contains(sid)) {
            return row.folderId;
        }
    }
    return {};
}

int AbstractGroupedModel::entryTypeAt(int row) const
{
    return (row >= 0 && row < m_rows.size()) ? m_rows.at(row).type : App;
}

QString AbstractGroupedModel::folderIdAt(int row) const
{
    return (row >= 0 && row < m_rows.size()) ? m_rows.at(row).folderId : QString();
}

QString AbstractGroupedModel::favoriteIdAt(int row) const
{
    return (row >= 0 && row < m_rows.size()) ? m_rows.at(row).favoriteId : QString();
}

int AbstractGroupedModel::indexOfFolder(const QString &folderId) const
{
    for (int i = 0; i < m_rows.size(); ++i) {
        if (m_rows.at(i).type == Folder && m_rows.at(i).folderId == folderId) {
            return i;
        }
    }
    return -1;
}

int AbstractGroupedModel::indexOfApp(const QString &favoriteId) const
{
    for (int i = 0; i < m_rows.size(); ++i) {
        if (m_rows.at(i).type == App && m_rows.at(i).favoriteId == favoriteId) {
            return i;
        }
    }
    return -1;
}

void AbstractGroupedModel::setRows(const QList<Row> &rows)
{
    // A reset tears down every delegate, so skip it when nothing changed — a
    // KAStats push that doesn't move the visible rows must not flash the grid.
    if (rows == m_rows) {
        return;
    }
    beginResetModel();
    m_rows = rows;
    endResetModel();
}

void AbstractGroupedModel::moveRowAt(int from, int to)
{
    if (from < 0 || to < 0 || from >= m_rows.size() || to >= m_rows.size() || from == to) {
        return;
    }
    // beginMoveRows wants the destination *before* the row is taken out, so a
    // forward move passes to + 1.
    const int dest = to > from ? to + 1 : to;
    beginMoveRows({}, from, from, {}, dest);
    m_rows.move(from, to);
    endMoveRows();
}
