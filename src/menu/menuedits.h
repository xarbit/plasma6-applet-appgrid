/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include "menu/menudocument.h"

#include <QSet>
#include <QString>
#include <QStringList>

#include <optional>

/**
 * @brief The edits of the menu editing, as pure functions on the user's
 * menu file (docs/menu-editing.md, "The schema").
 *
 * Each takes a document and gives the edited one; none reads KSycoca or a
 * file. What they cannot know - the names KDE's menu already shows in a
 * group (the system's too), the .directory files on disk - the caller
 * (MenuStore) passes in. Menu paths are KServiceGroup's ("Games/Arcade/",
 * the root ""); an app is its menu id ("org.kde.kate.desktop").
 */
namespace MenuEdits
{
/** @p appId into @p to as well: an <Include> there, any <Exclude> of it
 *  there removed - kmenuedit's paste after Copy. */
[[nodiscard]] MenuDocument copyApp(MenuDocument document, const QString &appId, const QString &to);

/** @p appId out of @p from: an <Exclude> there, any <Include> of it there
 *  removed. Out of its last group it leaves the menu (verified), so the
 *  caller offers this only while the app is in another group too. */
[[nodiscard]] MenuDocument removeApp(MenuDocument document, const QString &appId, const QString &from);

/** removeApp from @p from, copyApp to @p to. Moved back, the app is
 *  <Include>d where it started and <Exclude>d where it went: the file
 *  cannot tell what those menus' own rules take, so both stay - true, and
 *  harmless where the rules agree. */
[[nodiscard]] MenuDocument moveApp(MenuDocument document, const QString &appId, const QString &from, const QString &to);

/** The order of @p path's groups and apps: @p order holds the groups as
 *  "Name/" and the apps by id, as a <Layout>: <Merge type="menus"/> before
 *  the first group, so a new group shows first, and <Merge type="files"/>
 *  after the last app, so a new app shows last - kmenuedit writes that one
 *  before the first app (docs/menu-editing.md). Any <Layout> the file had
 *  for @p path goes. */
[[nodiscard]] MenuDocument reorder(MenuDocument document, const QString &path, const QStringList &order);

/** Sorted A–Z: the file's <Layout> for @p path removed, so KDE's default
 *  applies - groups, then apps, each by name in the user's language
 *  (verified). A menu the system gives a layout of its own falls back to
 *  that one. */
[[nodiscard]] MenuDocument sortByName(MenuDocument document, const QString &path);

/** A name no group in @p parent has: @p wanted with '/' made '-' (a name
 *  holds none, as kmenuedit makes it), then "wanted-2", "wanted-3" …
 *  Taken are @p shown (the names KDE's menu shows in @p parent, the
 *  system's included) and every <Menu> the file has there, deleted ones
 *  too - a new menu of such a name would be merged into it. */
[[nodiscard]] QString freeName(const MenuDocument &document, const QString &parent, const QString &wanted, const QSet<QString> &shown);

struct NewGroup {
    MenuDocument document;
    QString path;
};
/** A new group in @p parent, named freeName(@p name), shown by
 *  @p directoryFile (a .directory file name the caller writes). */
[[nodiscard]] NewGroup createGroup(MenuDocument document, const QString &parent, const QString &name, const QSet<QString> &shown, const QString &directoryFile);

/** Group @p from into @p into, by a <Move> in the root with full paths,
 *  <NotDeleted/> at the new path, its name made free there (@p shown: the
 *  names in @p into). A group moved before has its <Move> rewritten, not
 *  a second one added; moved back where it started, the <Move> goes (only
 *  AppGrid's own, in the root: a group kmenuedit moved gets a second
 *  <Move> after its one - the hand test checks KDE's order). It
 *  leaves the old parent's <Layout>. Nothing when @p into is @p from or
 *  inside it, or @p from is the root. */
[[nodiscard]] std::optional<NewGroup> moveGroup(MenuDocument document, const QString &from, const QString &into, const QSet<QString> &shown);

/** @p path shown by @p directoryFile: a group that had no .directory file
 *  of its own gets one to be renamed or given an icon. The file's earlier
 *  <Directory>s for it go (the last one wins anyway). */
[[nodiscard]] MenuDocument setDirectory(MenuDocument document, const QString &path, const QString &directoryFile);

/** @p path deleted: <Deleted/> there, as kmenuedit; its apps leave the
 *  menu with it (verified). */
[[nodiscard]] MenuDocument deleteGroup(MenuDocument document, const QString &path);

/** What the file says about @p path alone undone: every <Menu> of it
 *  removed, the groups made inside it with them, also where it stood
 *  before a <Move> (the moves stay). The apps it took in go back where
 *  they came from: their <Exclude>s elsewhere in the file go too (an app
 *  taken out of another group on purpose comes back there as well). Its
 *  renamed .directory is the caller's to remove. */
[[nodiscard]] MenuDocument restoreDefault(MenuDocument document, const QString &path);
}
