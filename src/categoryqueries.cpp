/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "categoryqueries.h"

#include "appmodel.h"

#include <QAbstractItemModel>
#include <QHash>
#include <QSet>

namespace CategoryQueries
{
QVariantMap appDataMap(const QModelIndex &index)
{
    // Under the one vocabulary (AppFields, review 2026-12-14 second round,
    // R1-A).
    AppFields::Fields fields;
    fields.name = index.data(AppFields::Name).toString();
    fields.icon = index.data(AppFields::IconName).toString();
    fields.genericName = index.data(AppFields::GenericName).toString();
    fields.comment = index.data(AppFields::Comment).toString();
    fields.desktopFile = index.data(AppFields::DesktopFile).toString();
    fields.installSource = index.data(AppFields::InstallSource).toString();
    return AppFields::toMap(fields, index.data(AppFields::StorageId).toString());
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

QVariantList groupByCategory(const QAbstractItemModel *model, const QStringList &order)
{
    if (!model) {
        return {};
    }

    QHash<QString, QVariantList> byCategory;
    QStringList firstMet;
    for (int row = 0; row < model->rowCount(); ++row) {
        const QModelIndex idx = model->index(row, 0);
        QVariantMap app = appDataMap(idx);
        app[QStringLiteral("proxyIndex")] = row;
        const auto categories = idx.data(AppModel::CategoriesRole).toStringList();
        for (const QString &category : categories) {
            if (!byCategory.contains(category)) {
                firstMet.append(category);
            }
            byCategory[category].append(app);
        }
    }

    QVariantList sections;
    for (const QString &category : order.isEmpty() ? firstMet : order) {
        if (const auto it = byCategory.constFind(category); it != byCategory.cend()) {
            sections.append(QVariantMap{
                {QStringLiteral("category"), category},
                {QStringLiteral("apps"), *it},
            });
        }
    }
    return sections;
}
}
