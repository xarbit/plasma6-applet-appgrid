/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include "apps/appmodel.h" // AppEntry
#include "menu/menutree.h" // MenuTree::RawFolder

#include <KService>

#include <QList>
#include <QString>
#include <QVector>

#include <optional>

/**
 * The single KServiceGroup walk feeding both AppGrid views (the flat app list
 * and the kmenuedit folder tree, #201). Both used to walk the XDG menu
 * independently with copy-pasted filter rules; this is the one place the menu
 * is read, so the no-display / non-application filtering lives once.
 *
 * One pass emits:
 *   - one AppEntry per service *occurrence* (an app reachable from several menu
 *     groups yields several), with its category key (categoryOf())
 *     and the folder it was reached through (@c folders, one); and
 *   - one RawFolder per menu subgroup (every level), for the folder tree.
 *
 * AppModelAssembly::assemble() dedups the occurrences into the flat list;
 * MenuTree::build() nests folders + occurrences into the navigable tree. Both
 * are pure and unit-tested; the scan is the only KSycoca-touching part.
 */
namespace MenuScanner
{
struct RawScan {
    QList<MenuTree::RawFolder> folders; ///< every subgroup, all depths
    QVector<AppEntry> occurrences; ///< one per app placement, pre-dedup
};

/**
 * Walk the menu once. An app's category is the key of the top-level group it
 * sits under (categoryOf(), the KDE menu's structure, kmenuedit's); an app at
 * the menu's root falls in "Other".
 */
[[nodiscard]] RawScan scan();

/** A top-level folder captioned like the root apps' category (KDE's German
 *  menu has "Sonstiges"): the root apps of @p raw join it, rather than show
 *  a second tab of the same name (review 2026-12-14, A12-DS). */
void shareRootCategory(RawScan &raw);

/** The key of the root apps' category, "Other": stored in settings like a
 *  folder's key, so never translated (rootCategoryLabel() is its name). One
 *  spelling (review 2026-12-15, A8-SO). */
[[nodiscard]] inline QString rootCategoryKey()
{
    return QStringLiteral("Other");
}

/** A category's key for an app in menu folder @p relPath: its top-level
 *  folder ("Games" for "Games/Arcade/"), the same in every language;
 *  rootCategoryKey() at the menu's root. */
[[nodiscard]] QString categoryOf(const QString &relPath);

/** The category @p category (a key, as categoryOf gives) after the group
 *  at @p from moved to @p to: the one it is in now where it was that
 *  category itself, a top-level group - "Utilities" after "Games/" went to
 *  "Utilities/Games/"; else as it was. For the category the launcher opens
 *  on (startCategory), which follows a move made in AppGrid. */
[[nodiscard]] QString categoryAfterMove(const QString &category, const QString &from, const QString &to);

/** The shown name of the root apps' category: "Other", translated. */
[[nodiscard]] QString rootCategoryLabel();

/**
 * The AppEntry for @p service, or nothing when it isn't a displayable
 * application. Shared by the walk and by favourites the menu doesn't list.
 * @p relPath is the folder the entry sits in, empty for none.
 */
[[nodiscard]] std::optional<AppEntry> entryFor(const KService::Ptr &service, const QString &relPath);
}
