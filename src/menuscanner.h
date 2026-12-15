/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include "appmodel.h" // AppEntry
#include "menutree.h" // MenuTree::RawFolder

#include <KService>

#include <QList>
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
 *     groups yields several), with its categories resolved for the active mode
 *     and the @c folderRelPath of the group it was reached through; and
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
 * Walk the menu once. An app's category is the top-level group it sits under
 * (the KDE menu's structure, kmenuedit's); an app at the menu's root falls in
 * rootCategoryLabel().
 */
[[nodiscard]] RawScan scan();

/** The category of the apps at the menu's root: "Other", translated. */
[[nodiscard]] QString rootCategoryLabel();

/**
 * The AppEntry for @p service, or nothing when it isn't a displayable
 * application (no-display, not an application, no Exec, no storage id). The
 * walk uses it for every menu entry; AppModel for the favourites the menu
 * doesn't list. @p topCategory is its top-level group's caption
 * (rootCategoryLabel() if empty), @p relPath the folder the entry sits in.
 */
[[nodiscard]] std::optional<AppEntry> entryFor(const KService::Ptr &service, const QString &topCategory, const QString &relPath);
}
