/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "menu/categoryqueries.h"

#include "apps/appmodel.h"

#include <QAbstractItemModel>
#include <QSet>

namespace CategoryQueries
{
QVariantMap appDataMap(const QModelIndex &index)
{
    // Under the one vocabulary (AppFields, review 2026-12-14 second round,
    // R1-A).
    return AppFields::toMap(AppFields::fieldsAt(index), index.data(AppFields::StorageId).toString());
}

QStringList nonEmptyCategories(const QAbstractItemModel *model, const QStringList &order, const std::function<bool(const QString &)> &isHidden)
{
    if (!model) {
        return {};
    }
    QSet<QString> present;
    QStringList firstMet;
    for (int row = 0; row < model->rowCount(); ++row) {
        const auto index = model->index(row, 0);
        // A favourite the menu does not list (#224) is kept out of the grid,
        // so its category would be a tab with nothing in it.
        if (index.data(AppModel::OutsideMenuRole).toBool() || isHidden(index.data(AppModel::StorageIdRole).toString())) {
            continue;
        }
        const auto categories = index.data(AppModel::CategoriesRole).toStringList();
        for (const auto &category : categories) {
            if (!present.contains(category)) {
                present.insert(category);
                firstMet.append(category);
            }
        }
    }
    QStringList shown;
    for (const QString &category : order.isEmpty() ? firstMet : order) {
        if (present.contains(category)) {
            shown.append(category);
        }
    }
    return shown;
}
}
