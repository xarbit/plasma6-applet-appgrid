/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include "menutree.h"

#include <QList>
#include <QString>
#include <QStringList>

/**
 * The apps grouped by category: a section per category, and within each the
 * category's subfolders - flat, under sub-headers, or as folder tiles. Pure
 * and unit-tested; CategoryRowsModel lays the result out in rows.
 *
 * The grouping keeps the order the apps come in: the sort (AppRanking) is the
 * one place that orders them (owner's decision 2026-12-15: grouping is not a
 * sort).
 */
namespace CategoryLayout
{
/** How a category shows its subfolders. The values are the setting's. */
enum class Subfolders {
    Flat = 0, ///< all its apps in one group
    Titled = 1, ///< its own apps, then a group per subfolder under a sub-header
    Folders = 2, ///< its own apps, then a tile per subfolder that opens it
};

/** One shown app, in the sort's order. */
struct App {
    QStringList categories; ///< keys (MenuScanner::categoryOf)
    QStringList folders; ///< every menu folder it sits in (AppEntry::folders)
};

/** An app (its index in the apps) or a subfolder's tile. */
struct Item {
    int app = -1;
    QString folder; ///< a tile: the subfolder's menu path
    QList<int> members; ///< a tile: its apps, in the sort's order

    bool operator==(const Item &) const = default;
};

/** The category's own apps (folder empty), or one subfolder's. */
struct Group {
    QString folder;
    QList<Item> items;

    bool operator==(const Group &) const = default;
};

struct Section {
    QString category;
    QList<Group> groups;

    bool operator==(const Section &) const = default;
};

/** The first-level subfolder of @p category that menu folder @p folder is in
 *  ("Education/Mathematics/" for "Education/Mathematics/Algebra/"); empty
 *  for the category's own folder and for a folder outside it. */
[[nodiscard]] QString subfolderOf(const QString &folder, const QString &category);

/** The sections of @p order's categories, in its order (empty: every
 *  category, as first met), each with the apps of @p apps that belong to it,
 *  grouped as @p mode says. A subfolder's place is its place in @p folders
 *  (the menu's order). A group or a section with no app is left out. */
[[nodiscard]] QList<Section> sections(const QList<App> &apps, const QStringList &order, const QList<MenuTree::RawFolder> &folders, Subfolders mode);
}
