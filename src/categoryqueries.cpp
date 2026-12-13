/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "categoryqueries.h"

#include "appmodel.h"

#include <QAbstractItemModel>
#include <QCollator>
#include <QHash>
#include <QMap>
#include <QSet>

#include <algorithm>

namespace CategoryQueries
{
QVariantMap appDataMap(const QModelIndex &index)
{
    QVariantMap map;
    map[QStringLiteral("name")] = index.data(AppModel::NameRole);
    map[QStringLiteral("iconName")] = index.data(AppModel::IconRole);
    map[QStringLiteral("desktopFile")] = index.data(AppModel::DesktopFileRole);
    map[QStringLiteral("storageId")] = index.data(AppModel::StorageIdRole);
    map[QStringLiteral("comment")] = index.data(AppModel::CommentRole);
    map[QStringLiteral("installSource")] = index.data(AppModel::InstallSourceRole);
    return map;
}

void sortForDisplay(QStringList &categories)
{
    QCollator collator;
    collator.setCaseSensitivity(Qt::CaseInsensitive);
    std::sort(categories.begin(), categories.end(), [&collator](const QString &a, const QString &b) {
        return collator.compare(a, b) < 0;
    });
}

void orderLike(QStringList &categories, const QStringList &order)
{
    QStringList known;
    QStringList rest;
    for (const QString &category : std::as_const(categories)) {
        (order.contains(category) ? known : rest).append(category);
    }
    std::sort(known.begin(), known.end(), [&order](const QString &a, const QString &b) {
        return order.indexOf(a) < order.indexOf(b);
    });
    sortForDisplay(rest);
    categories = known + rest;
}

QStringList nonEmptyCategories(const QAbstractItemModel *model, const std::function<bool(const QString &)> &isHidden)
{
    if (!model) {
        return {};
    }
    QSet<QString> categories;
    for (int row = 0; row < model->rowCount(); ++row) {
        const auto index = model->index(row, 0);
        if (isHidden(index.data(AppModel::StorageIdRole).toString())) {
            continue;
        }
        // A favourite the menu does not list (#224) is kept out of the grid,
        // so its bucket would be a tab with nothing in it.
        if (index.data(AppModel::OutsideMenuRole).toBool()) {
            continue;
        }
        const auto appCategories = index.data(AppModel::CategoriesRole).toStringList();
        for (const auto &category : appCategories) {
            categories.insert(category);
        }
    }
    QStringList list = categories.values();
    sortForDisplay(list);
    return list;
}

QVariantList groupByCategory(const QAbstractItemModel *model, const QStringList &order)
{
    if (!model) {
        return {};
    }

    QHash<QString, QVariantList> byCategory;
    for (int row = 0; row < model->rowCount(); ++row) {
        const QModelIndex idx = model->index(row, 0);
        QVariantMap app = appDataMap(idx);
        app[QStringLiteral("proxyIndex")] = row;
        const auto categories = idx.data(AppModel::CategoriesRole).toStringList();
        for (const QString &category : categories) {
            byCategory[category].append(app);
        }
    }

    // Sections in the model's category order (the menu's in system mode).
    QStringList categories = byCategory.keys();
    orderLike(categories, order);
    QVariantList sections;
    sections.reserve(categories.size());
    for (const QString &category : std::as_const(categories)) {
        sections.append(QVariantMap{
            {QStringLiteral("category"), category},
            {QStringLiteral("apps"), byCategory.value(category)},
        });
    }
    return sections;
}
}
