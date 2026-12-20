/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include "menu/menutree.h"

#include <QList>
#include <QString>
#include <QStringList>

/**
 * The apps grouped by category: a section per category - its own apps, then a
 * group per first-level subfolder, which the view shows under a sub-header -
 * each group in the menu editor's order (#223). Pure and unit-tested;
 * CategoryRowsModel lays the result out in rows.
 *
 * The category views follow the menu, as kmenuedit arranges it; the sort
 * (A-Z, Most Used) is the flat grid's (owner's decision 2026-12-15).
 */
namespace CategoryLayout
{
/** One app, as the model holds it. */
struct App {
    QStringList categories; ///< keys (MenuScanner::categoryOf)
    QStringList folders; ///< every menu folder it sits in (AppEntry::folders)
    QList<int> menuPositions; ///< its place in the menu in each folder, parallel to folders
};

/** The category's own apps (folder empty), or one first-level subfolder's -
 *  a deeper folder's apps fold into it. Indexes into the apps. */
struct Group {
    QString folder;
    QList<int> apps;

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
 *  category, as first met), each with the apps of @p apps that belong to it:
 *  its own first, then a group per subfolder in the menu's order (its place
 *  in @p folders); within a group the menu's order, an app it does not place
 *  after, as it came. A group or a section with no app is left out. */
[[nodiscard]] QList<Section> sections(const QList<App> &apps, const QStringList &order, const QList<MenuTree::RawFolder> &folders);
}
