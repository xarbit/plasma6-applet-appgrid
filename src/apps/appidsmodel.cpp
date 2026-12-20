/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "apps/appidsmodel.h"

#include "favorites/documentinfo.h"

#include <KSycoca>

AppIdsModel::AppIdsModel(QObject *parent)
    : QAbstractListModel(parent)
{
    const auto refresh = [this]() {
        m_fields.clear();
        appsChanged();
    };
    connect(KSycoca::self(), &KSycoca::databaseChanged, this, refresh);
    // A document favourite's file, learnt or changed (DocumentInfo).
    connect(DocumentInfo::instance(), &DocumentInfo::changed, this, refresh);
}

int AppIdsModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : int(m_ids.size());
}

QVariant AppIdsModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_ids.size()) {
        return {};
    }
    const QString &id = m_ids.at(index.row());
    return role == StorageIdRole ? QVariant(id) : AppFields::value(m_fields.fields(id), id, role);
}

QHash<int, QByteArray> AppIdsModel::roleNames() const
{
    const QHash<int, QByteArray> all = AppFields::roleNames();
    QHash<int, QByteArray> roles;
    for (const int role : {StorageIdRole, NameRole, IconNameRole, GenericNameRole, CommentRole, DesktopFileRole, InstallSourceRole}) {
        roles.insert(role, all.value(role));
    }
    return roles;
}

QString AppIdsModel::storageIdAt(int row) const
{
    return m_ids.value(row);
}

void AppIdsModel::setIds(const QStringList &ids)
{
    if (ids == m_ids) {
        return;
    }
    const bool countChanges = ids.size() != m_ids.size();
    beginResetModel();
    m_ids = ids;
    endResetModel();
    if (countChanges) {
        Q_EMIT countChanged();
    }
}

void AppIdsModel::appsChanged()
{
    if (!m_ids.isEmpty()) {
        Q_EMIT dataChanged(index(0), index(int(m_ids.size()) - 1));
    }
}
