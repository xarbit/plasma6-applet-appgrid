/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include <functional>

#include <QStringList>
#include <QVariantList>
#include <QVariantMap>

class QAbstractItemModel;
class QModelIndex;

/**
 * Pure read-only category navigation over an app model, extracted from
 * AppFilterModel so the grouping is testable with a stub model and kept off the
 * filter/sort hot path. Mirrors the SearchRanking / FavoritesFolderLogic
 * pure-helper pattern.
 */
namespace CategoryQueries
{
/** The app fields a row exposes to QML (name, iconName, desktopFile, storageId,
 *  comment, installSource). Callers add their own extra keys on top. */
[[nodiscard]] QVariantMap appDataMap(const QModelIndex &index);

/** The categories of @p order (the model's, in the menu's order; empty: as
 *  first met in @p model) with at least one app of @p model shown: one
 *  @p isHidden(storageId) keeps out, or one outside the menu, shows in none. */
[[nodiscard]] QStringList nonEmptyCategories(const QAbstractItemModel *model, const QStringList &order, const std::function<bool(const QString &)> &isHidden);

/** Group @p model's rows into [{category, apps:[appDataMap + proxyIndex]}]:
 *  a section per category of @p order (the model's, in the menu's order;
 *  empty: as first met) that has an app. */
[[nodiscard]] QVariantList groupByCategory(const QAbstractItemModel *model, const QStringList &order = {});
}
