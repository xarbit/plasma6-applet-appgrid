/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include "abstractgroupedmodel.h"
#include "menudocument.h"
#include "menutree.h"

#include <QPointer>
#include <QSet>
#include <QString>

#include <functional>
#include <optional>
#include <utility>

class KLocalizedString;
class MenuStore;

/**
 * @brief Multi-level category folders over the app-menu tree (#201).
 *
 * A navigable cursor onto a MenuTree::Node tree. AbstractGroupedModel only
 * speaks one level (App leaves + Folder groups with flat members), so instead of
 * nesting Folder rows this model rebases: the visible rows are always the
 * children of the current path, and entering a folder moves the cursor down
 * rather than opening another model. That keeps the existing folder UI and its
 * row contract unchanged while supporting arbitrary menu depth.
 *
 * Editable while arranging the system categories is on (allowEditing, the
 * setting; docs/menu-editing.md): its edits go to the user's menu file
 * through MenuStore and show at once on the tree (MenuTree's edits), which
 * KSycoca's rebuild then replaces. Off, authoring is kmenuedit's. The tree is
 * handed in whole (the
 * production KServiceGroup walk builds it and refeeds it on KSycoca changes);
 * this class owns only navigation, so it has no KSycoca dependency and is
 * unit-tested against a synthetic tree.
 */
class MenuTreeModel : public AbstractGroupedModel
{
    Q_OBJECT
    Q_PROPERTY(bool canGoBack READ canGoBack NOTIFY pathChanged)
    Q_PROPERTY(QString currentPath READ currentPath NOTIFY pathChanged)
    Q_PROPERTY(QString currentFolderName READ currentFolderName NOTIFY pathChanged)
    // When true, folders with no app anywhere in their subtree are dropped from
    // the listing ("hide empty categories"). Live: toggling rebuilds the rows.
    Q_PROPERTY(bool hideEmpty READ hideEmpty WRITE setHideEmpty NOTIFY hideEmptyChanged)
    // The setting "Arrange system categories with AppGrid": with a store,
    // the model is editable.
    Q_PROPERTY(bool allowEditing READ allowEditing WRITE setAllowEditing NOTIFY editableChanged)
    // The top-level groups, the category tabs' own, in the menu's order, each
    // {path, name, icon}: an edit shows on the tabs at once, before KSycoca
    // has read it (the apps' model follows it then).
    Q_PROPERTY(QVariantList categories READ categories NOTIFY categoriesChanged)

public:
    explicit MenuTreeModel(QObject *parent = nullptr);

    /** Replace the whole menu tree, keeping the open folder and the category
     *  floor while they still exist (every KSycoca change rebuilds the tree:
     *  an install, a menu edit). */
    void setTree(MenuTree::Node root);

    /** Where the edits are written; none, the model is not editable. */
    void setStore(MenuStore *store);
    [[nodiscard]] bool allowEditing() const
    {
        return m_allowEditing;
    }
    void setAllowEditing(bool allow);
    [[nodiscard]] bool isEditable() const override
    {
        return m_allowEditing && m_store;
    }

    // The edits of an app (docs/menu-editing.md, "The schema"). Each is one
    // edit of the menu file, shown at once; false, and nothing changed, when
    // the model is not editable, the store could not write, or there is
    // nothing to do. Paths are menu paths ("Games/", the root "").

    /** @p storageIds out of the folder at @p from and into the one at @p to;
     *  nothing when one of them is not in @p from. */
    Q_INVOKABLE bool moveApps(const QStringList &storageIds, const QString &from, const QString &to);
    /** @p storageIds into the folder at @p to, and out of every other one
     *  under @p scope (it and those inside it; "": the whole menu) they are
     *  in - one edit: "Move from Both Categories to" where an app shown
     *  once is in several (All apps, a tab, a section). There, it is then
     *  in @p to alone. Nothing when that changes nothing. */
    Q_INVOKABLE bool moveAppsUnder(const QStringList &storageIds, const QString &scope, const QString &to);
    /** @p storageIds into the folder at @p to as well. */
    Q_INVOKABLE bool copyApps(const QStringList &storageIds, const QString &to);
    /** @p storageIds out of the folder at @p from - only those in another
     *  folder too: out of its last one an app would leave the menu. */
    Q_INVOKABLE bool removeApps(const QStringList &storageIds, const QString &from);
    /** Every folder @p storageId is in ("Also in"), the root as "". */
    [[nodiscard]] Q_INVOKABLE QStringList placesOf(const QString &storageId) const;
    /** Every group, in the tree's order, for the menus' "Move to" / "Copy
     *  to" / "Also in": { path, name, depth (1 for a category), takesApps
     *  (acceptsApps) }. */
    [[nodiscard]] Q_INVOKABLE QVariantList groups() const;
    /** The apps in the group at @p path and its groups, each once: what
     *  deleting it takes out of the menu, for its confirmation. */
    [[nodiscard]] Q_INVOKABLE int appCount(const QString &path) const;
    /** Whether the group at @p path is the user's own (made in AppGrid or the
     *  Menu Editor): it has no default to restore, only Delete. */
    [[nodiscard]] Q_INVOKABLE bool isOwnGroup(const QString &path) const;

    // The edits of a group. A tab is a top-level group: the same calls.

    /** A new group in the folder at @p parent named @p name and shown by
     *  @p icon (none: empty), with @p storageIds moved into it from
     *  @p parent (those that are there). Its menu path, or empty. */
    Q_INVOKABLE QString createGroup(const QString &parent, const QString &name, const QStringList &storageIds = {}, const QString &icon = {});
    /** The group at @p path named @p name: its .directory's copy, in every
     *  language (the translations go, docs/menu-editing.md). */
    Q_INVOKABLE bool renameGroup(const QString &path, const QString &name);
    /** The group at @p path named @p name and shown by @p icon, one edit
     *  ("Edit…"); either left as it is when unchanged or empty. */
    Q_INVOKABLE bool editGroup(const QString &path, const QString &name, const QString &icon);
    /** The group at @p path shown by @p icon. */
    Q_INVOKABLE bool setGroupIcon(const QString &path, const QString &icon);
    /** The group at @p path into the one at @p into (a tab becomes a
     *  sub-group), its name made free there. Its new path, or empty - not
     *  into itself or below it, not where it is. The open folder follows it. */
    Q_INVOKABLE QString moveGroup(const QString &path, const QString &into);
    /** The group at @p path deleted, as kmenuedit: its apps leave the menu
     *  with it. A restore brings it back (MenuStore's saved states). */
    Q_INVOKABLE bool deleteGroup(const QString &path);
    /** Whether deleteGroup() takes @p path: not Lost & Found (an
     *  OnlyUnallocated group) nor one holding it - the apps of no category
     *  would leave every menu, KDE's own included. */
    [[nodiscard]] Q_INVOKABLE bool canDeleteGroup(const QString &path) const;
    /** Whether restoreGroup() has anything to undo at @p path. */
    [[nodiscard]] Q_INVOKABLE bool isChangedGroup(const QString &path) const;
    /** Whether sortGroup() would throw away an order set by hand at @p path. */
    [[nodiscard]] Q_INVOKABLE bool hasOwnOrder(const QString &path) const;
    /** The group at @p path back to the system's (its name and icon too).
     *  Shown when KSycoca has read it: what the system gives it is KDE's. */
    Q_INVOKABLE bool restoreGroup(const QString &path);
    /** The group at @p path sorted A–Z, groups then apps, by KDE in the
     *  user's language; shown when KSycoca has read it. */
    Q_INVOKABLE bool sortGroup(const QString &path);
    /** The group at @p path placed right before its sibling @p before
     *  (empty: last), the others of its parent kept in order - a tab's Move
     *  Left / Move Right and its drag. Nothing when it is there already. */
    Q_INVOKABLE bool placeGroup(const QString &path, const QString &before);
    /** The apps of the group at @p path in the order @p storageIds gives
     *  (those it does not list after them, as they were), its groups kept
     *  in theirs - an app dragged along the sections. Nothing when that is
     *  the order already. */
    Q_INVOKABLE bool placeApps(const QString &path, const QStringList &storageIds);
    /** @p storageIds into the group at @p to - moved from @p from, or with
     *  @p copy added - and put in the order @p order gives there: one edit,
     *  one note (an app dragged into another section; review 2026-12-20,
     *  K8 - it was two). */
    Q_INVOKABLE bool putApps(const QStringList &storageIds, const QString &from, const QString &to, const QStringList &order, bool copy);

    // The menu's saved states (MenuStore), for the settings' "Restore an
    // earlier menu…".

    /** Newest first, the first one last: each {id, when (a QDateTime), first
     *  (the menu before AppGrid's first change), changes (what was changed
     *  after it, in the user's words, oldest first)}. Empty without a store. */
    [[nodiscard]] Q_INVOKABLE QVariantList savedStates() const;
    /** The menu put back as it was in state @p id - every change after it
     *  undone; the menu as it was saved first, so this is undone the same
     *  way. Shown when KSycoca has read it. */
    Q_INVOKABLE bool restoreState(const QString &id);

    // Reordering the folder shown, by dragging, as the favourites do: the
    // rows move live, the order is written on commit (MenuEdits::reorder).
    // The rows are its groups, then its apps: a group moves among the
    // groups, an app among the apps. Not where the rows mix two menus (the
    // root's apps joined to a category's floor).

    /** Start dragging the row @p row; false when that cannot be reordered. */
    bool beginDrag(int row) override;
    /** Where the dragged row is now; -1 when none is. */
    [[nodiscard]] int dragRow() const override;
    /** The dragged row to @p row, kept among its kind. */
    void dragTo(int row) override;
    /** The order written, and shown; the rows go back when it cannot be. */
    void commitDrag() override;
    /** The rows as they were. */
    void cancelDrag() override;
    /** One move by the keyboard: begin, to, commit. False when nothing moved. */
    bool moveEntry(int fromRow, int toRow) override;
    [[nodiscard]] bool isDragging() const override
    {
        return !m_dragKey.isEmpty();
    }

    // The gestures' edits (AbstractGroupedModel), on the folder shown.

    /** Groups hold groups, at any depth. */
    [[nodiscard]] bool nestedGroups() const override
    {
        return true;
    }
    /** @p sid from the folder shown into its group @p folderId (moveApps). */
    void addToFolder(const QString &folderId, const QString &sid) override;
    /** A group in the folder shown, of @p sids from it (createGroup). */
    QString createFolderFromMembers(const QStringList &sids, const QString &name = {}) override;
    /** Not the menus of the unallocated apps (MenuStore::unallocatedMenus):
     *  an app moved into one would leave the menu. */
    [[nodiscard]] bool acceptsApps(const QString &folderId) const override;
    /** The group @p folderId into @p intoFolderId (moveGroup). */
    bool moveFolderInto(const QString &folderId, const QString &intoFolderId) override;
    /** The group of the folder shown that holds @p sid itself (not deeper);
     *  the folder shown when it is there; else empty. */
    [[nodiscard]] QString folderOfMember(const QString &sid) const override;

    [[nodiscard]] bool hideEmpty() const
    {
        return m_hideEmpty;
    }
    void setHideEmpty(bool enabled);

    /** The apps the user hid: no row, no preview icon, not launched with
     *  the folder; a folder of hidden apps only is empty (QA 2026-12-14,
     *  QA11). */
    void setHiddenApps(const QStringList &storageIds);

    /** Set the navigation floor and show it: the listing roots at @p relPath
     *  (empty = all categories) and Back never climbs above it. The category bar
     *  uses this so a selected category tab shows that category's contents flat
     *  with its subfolders, and going back lands at the category, not all
     *  categories (#201). Tolerates a missing trailing slash.
     *  @p withRootApps: the menu-root apps belong to this category too (they
     *  joined the folder's, MenuScanner::shareRootCategory) and show at the
     *  floor beside its own (review 2026-12-15, A2-SO). */
    Q_INVOKABLE void setRootPath(const QString &relPath, bool withRootApps = false);
    /** The apps at the menu's root and nothing else: the category of those
     *  apps ("Other") has no folder of its own to root at. */
    Q_INVOKABLE void showRootApps();

    /** Descend into the folder at @p relPath. Tolerates a missing trailing slash
     *  (the category bar's menu path is stored without it). No-op if absent. */
    Q_INVOKABLE void enterFolder(const QString &relPath);
    /** Storage ids of the apps directly in the folder at @p relPath (not in its
     *  subfolders), for its "Launch All". Tolerates a missing trailing slash;
     *  empty if the folder is absent. */
    [[nodiscard]] Q_INVOKABLE QStringList folderAppIds(const QString &relPath) const;

    /** Step up one level; a no-op at the root floor. */
    Q_INVOKABLE void goBack();

    [[nodiscard]] bool canGoBack() const
    {
        return m_path != m_rootPath;
    }
    [[nodiscard]] QString currentPath() const
    {
        return m_path;
    }
    [[nodiscard]] QString currentFolderName() const;

    [[nodiscard]] QVariantList categories() const;

Q_SIGNALS:
    void pathChanged();
    void categoriesChanged();
    /** The group at @p from moved to @p to (moveGroup), in the user's menu. */
    void groupMoved(const QString &from, const QString &to);
    void hideEmptyChanged();

private:
    // Rebuild the visible rows from the node at m_path: child folders become
    // Folder rows (with a gathered 2x2 preview), direct apps become App rows.
    void rebuildRows();

    // One edit through the store, then @p show on the tree and the rows.
    // @p note: what it changed, in the user's words, kept with the state it
    // can be undone to (MenuStore::noteChange).
    bool applyEdit(const std::function<MenuDocument(MenuDocument)> &edit, const std::function<void(MenuTree::Node &)> &show, const QString &note);
    // The notes, each a whole sentence for the translators (review
    // 2026-12-20, U7): an app by its name, a group by its name; the top
    // level and a count of apps have sentences of their own.
    // appsNote: @p one names the one app (%1), @p many counts them (%1);
    // @p groupNames fill the rest. groupNote: @p named takes the group at
    // @p path next, @p top is said for the top level.
    [[nodiscard]] QString leafName(const QString &storageId) const;
    [[nodiscard]] QString groupName(const QString &path) const;
    [[nodiscard]] QString
    appsNote(const QStringList &storageIds, const KLocalizedString &one, const KLocalizedString &many, const QStringList &groupNames) const;
    [[nodiscard]] QString groupNote(const QString &path, const KLocalizedString &named, const KLocalizedString &top) const;
    [[nodiscard]] QString movedNote(const QStringList &storageIds, const QString &from, const QString &to) const;
    [[nodiscard]] QString addedNote(const QStringList &storageIds, const QString &to) const;
    // Whether @p node's .directory file names other groups too.
    [[nodiscard]] bool sharesDirectoryFile(const MenuTree::Node &node) const;
    // The names of the groups in the folder at @p path, as menu <Name>s.
    [[nodiscard]] QSet<QString> groupNamesIn(const QString &path) const;
    // The folder shown, and the floor, after the folder at @p from went to
    // @p to (empty: it is gone - then its parent).
    void followFolder(const QString &from, const QString &to);
    // The leaf of @p storageId in the folder at @p path, for a copy elsewhere.
    [[nodiscard]] std::optional<MenuTree::AppLeaf> leafIn(const QString &path, const QString &storageId) const;
    // The <Layout> of the group at @p target with @p storageIds after its
    // apps, as they are shown once added; empty when the group has no layout
    // of its own in @p document, for KDE then sorts it by name.
    [[nodiscard]] QStringList layoutWith(const MenuDocument &document, const QString &target, const QStringList &storageIds) const;

    // The rows of the kind @p row is: [first, end).
    [[nodiscard]] std::pair<int, int> kindRange(int row) const;

    // The dragged row: its folderId or favoriteId; empty, none.
    QString m_dragKey;
    QPointer<MenuStore> m_store;
    // The groups that take no app (MenuStore::unallocatedMenus), read with
    // each tree.
    QSet<QString> m_unallocated;
    // The categories last told (categoriesChanged).
    QVariantList m_categories;
    bool m_allowEditing = false;
    MenuTree::Node m_root;
    QString m_path; // current node relPath; empty = root
    QString m_rootPath; // navigation floor; Back never climbs above it
    bool m_hideEmpty = false;
    QSet<QString> m_hidden;
    [[nodiscard]] bool isHidden(const QString &storageId) const
    {
        return m_hidden.contains(storageId);
    }
    // Where the menu-root apps show: only in the tree (Normal), as the whole
    // view (Only: showRootApps(), the root without its folders), or at the
    // floor beside the folder's own (Also: setRootPath(…, true), A2-SO).
    enum class RootApps {
        Normal,
        Only,
        Also,
    };
    RootApps m_rootApps = RootApps::Normal;

    // 2x2 folder preview.
    static constexpr int kPreviewMembers = 4;
};
