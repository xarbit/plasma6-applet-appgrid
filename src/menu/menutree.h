/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include <QList>
#include <QString>
#include <QStringList>

#include <functional>
#include <optional>

#include <vector>

/**
 * @brief Pure, read-only model of the XDG application-menu tree (issue #201).
 *
 * The kmenuedit menu is an arbitrary-depth tree of folders (.directory groups)
 * holding apps. AppGrid is a reader: kmenuedit authors the tree, the .directory
 * files own folder names/icons, KServiceGroup hands us the structure. This
 * namespace is the in-memory shape plus the pure assembly over it, so the build
 * and the preview/navigation maths are unit-tested without KSycoca — the
 * production KServiceGroup walk only has to emit the flat Raw* inputs.
 *
 * Single-level grouped models (AbstractGroupedModel) can't express folders
 * inside folders, so MenuTreeModel navigates this tree one level at a time
 * instead — see menutreemodel.h.
 */
namespace MenuTree
{

/** An app sitting directly in a folder: its id and name, pre-extracted from
 *  KService. Its icon comes through AppFieldsCache like every app's. */
struct AppLeaf {
    QString storageId;
    QString name;
};

/** One menu folder and everything directly under it. @c relPath is the canonical
 *  trailing-slash menu path ("Education/", "Education/Science/"); the root is the
 *  empty path with no name/icon. */
struct Node {
    QString relPath;
    QString name;
    QString icon;
    /** Its .directory file's name, as RawFolder's. */
    QString directoryFile;
    std::vector<Node> folders;
    std::vector<AppLeaf> apps;
    /** Its place among its parent's entries, as RawFolder's. */
    int position = -1;
};

/** A folder as the KServiceGroup walk sees it: its menu path plus the .directory
 *  caption + icon. */
struct RawFolder {
    QString relPath;
    QString name;
    QString icon;
    /** The file name of the .directory that names it ("kf6-utilities.directory"),
     *  empty when none does: what a rename or an icon writes a copy of
     *  (MenuStore::setGroupLook, docs/menu-editing.md). */
    QString directoryFile = {};
    /** Its place among its parent's entries as the menu lists them, groups
     *  and apps together (0 first); -1 unknown. What keeps a group's mix of
     *  groups and apps when AppGrid writes its order (review 2026-12-27,
     *  A2-DS). */
    int position = -1;
};

/** An app placement: the menu path of the folder it belongs to (empty = root)
 *  plus the leaf itself. An app reachable from several groups yields several. */
struct RawApp {
    QString folderRelPath;
    AppLeaf leaf;
};

/** Assemble the node tree. Folders are linked under their parent path (shallow
 *  first, so the parent always exists); an orphan whose parent is missing falls
 *  back to the root. Apps drop into the node whose relPath matches, else root. */
[[nodiscard]] Node build(const QList<RawFolder> &folders, const QList<RawApp> &apps);

/** Up to @p max representative leaf storage ids from @p node's subtree (its own
 *  apps first, then descendants depth-first) for the 2x2 folder preview,
 *  leaving out those @p skip names (hidden apps). */
[[nodiscard]] QStringList previewMembers(const Node &node, int max, const std::function<bool(const QString &)> &skip = {});

/** The node at exact @p relPath (empty returns @p root), or nullptr if absent. */
[[nodiscard]] const Node *findNode(const Node &root, const QString &relPath);

/** Parent of a menu path: "Education/Science/" -> "Education/"; one level -> "".
 *  Tolerates a missing trailing slash. */
[[nodiscard]] QString parentPath(const QString &relPath);

/** The node at exact @p relPath, to change; nullptr if absent. */
[[nodiscard]] Node *findNode(Node &root, const QString &relPath);

// An edit shown at once, before KSycoca has read it back (docs/menu-editing.md,
// "Shown at once"): the same change on the tree the views are built from.

/** Every folder @p storageId sits in, in the tree's order ("" for the root). */
[[nodiscard]] QStringList placesOf(const Node &root, const QString &storageId);

/** @p storageId out of the folder at @p from; false when it is not there. */
bool removeApp(Node &root, const QString &storageId, const QString &from);

/** @p app into the folder at @p to, last, unless it is there already; false
 *  when there is no such folder. */
bool addApp(Node &root, const AppLeaf &app, const QString &to);

/** @p folder as the last folder of the one at @p parent, its relPath (and its
 *  folders') made to sit there; false when there is no such parent. */
bool addFolder(Node &root, Node folder, const QString &parent);

/** The folder at @p path out of the tree, with all in it; nothing when there
 *  is none (or @p path is the root). */
std::optional<Node> takeFolder(Node &root, const QString &path);

/** @p node at @p relPath: its own and every folder's below it. */
void rePath(Node &node, const QString &relPath);

} // namespace MenuTree
