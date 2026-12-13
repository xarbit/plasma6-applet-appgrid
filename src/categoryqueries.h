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
/** Sort @p categories the one way the bar shows them: by the user's
 *  locale, case-insensitive ("Ärzte" beside "Arbeit", not after "Z"). */
void sortForDisplay(QStringList &categories);

/** Order @p categories like @p order (the model's category list: the menu's
 *  order in system mode); any not in it follow, sortForDisplay'd. */
void orderLike(QStringList &categories, const QStringList &order);

/** The app fields a row exposes to QML (name, iconName, desktopFile, storageId,
 *  comment, installSource). Callers add their own extra keys on top. */
[[nodiscard]] QVariantMap appDataMap(const QModelIndex &index);

/** The categories of @p model's rows that @p isHidden(storageId) keeps out
 *  are skipped: the categories with at least one shown app, in display order
 *  (sortForDisplay). */
[[nodiscard]] QStringList nonEmptyCategories(const QAbstractItemModel *model, const std::function<bool(const QString &)> &isHidden);

/** Group @p model's rows into [{category, apps:[appDataMap + proxyIndex]}],
 *  one section per category an app declares, in @p order (the model's
 *  category order; the menu's in system mode). */
[[nodiscard]] QVariantList groupByCategory(const QAbstractItemModel *model, const QStringList &order = {});
}
