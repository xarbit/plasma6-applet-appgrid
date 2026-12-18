/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include "abstractgroupedmodel.h"
#include "favoriteid.h"
#include "favoritesfolderlogic.h"

#include <QSet>
#include <QTimer>
#include <QVariantList>

/**
 * @brief The favourites tab: favourites in the user's arrangement, with
 * folders (issue #18).
 *
 * Three inputs, one rule each:
 *  - the layout (setStoredLayout(), from LaunchStateStore) is the user's
 *    arrangement. Only a user edit here changes it, and every user edit emits
 *    layoutEdited() once, for the store to save;
 *  - the favourites (setFavorites(), from KActivities) say which apps are
 *    favourites. They never change the layout: the rows show the layout
 *    filtered to the favourites - folder members included - and favourites the
 *    layout does not place yet after it, in KActivities order;
 *  - a drag is a session on a copy of the layout (beginDrag/dragTo, then
 *    commitDrag or cancelDrag): the rows follow the cursor, and only a commit
 *    edits the layout. A drag that never ends leaves the layout as it was.
 *
 * An app added through AppGrid (a drag in from another tab, "add to folder")
 * shows at once, before KActivities lists it: it is held as pending until the
 * favourites contain it.
 */
class FavoritesGroupedModel : public AbstractGroupedModel
{
    Q_OBJECT
    // The folders, in the order they show: for the "Add to Folder" menus.
    Q_PROPERTY(QVariantList favoriteFolders READ favoriteFolders NOTIFY foldersChanged)
    // Whether folders render as tiles (true) or fold out into their members in
    // place (false). Toggling only collapses/expands folders where they sit; it
    // never reorders the favourites (issue #200).
    Q_PROPERTY(bool groupingEnabled READ groupingEnabled WRITE setGroupingEnabled NOTIFY groupingEnabledChanged)
    // "Sort favourites alphabetically": the rows by name instead of the
    // arrangement, which then cannot be changed by moving or dragging.
    Q_PROPERTY(bool sortAlphabetically READ sortAlphabetically WRITE setSortAlphabetically NOTIFY sortAlphabeticallyChanged)
    // Drill-in-place navigation (issue #18): the visible rows are the top level
    // (folders + loose apps) or, inside a folder, that folder's members.
    Q_PROPERTY(bool canGoBack READ canGoBack NOTIFY pathChanged)
    Q_PROPERTY(QString currentPath READ currentPath NOTIFY pathChanged)
    Q_PROPERTY(QString currentFolderName READ currentFolderName NOTIFY pathChanged)
    // A drag session is open (beginDrag / beginDragNew until commit or cancel).
    Q_PROPERTY(bool dragging READ isDragging NOTIFY draggingChanged)

public:
    explicit FavoritesGroupedModel(QObject *parent = nullptr);

    [[nodiscard]] bool isEditable() const override
    {
        return true;
    }

    // --- Inputs ---
    /** How an app's id becomes its menu id, the one KActivities stores
     *  (AppGridFavoritesModel::menuIdOf). Every id that comes in - from the
     *  store, KActivities or the UI - is made one spelling with it, the
     *  KActivities one: a document dropped as "file:///…" and stored as
     *  its path, an app by its file name and by its menu id, were two, and
     *  the favourite showed outside its folder (#243). Without a resolver,
     *  documents are still made one; apps are taken as they come. */
    void setMenuIdResolver(FavoriteId::MenuIdResolver resolver);
    /** @p sid in the one spelling (setMenuIdResolver), scheme stripped. */
    [[nodiscard]] QString canonicalId(const QString &sid) const;

    /** The stored arrangement (store load, or another launcher's save). */
    void setStoredLayout(const FavoritesFolderLogic::Layout &arrangement);
    /** The favourites, in KActivities order, once KActivities can say them.
     *  Until the first call they are not known, and everything the layout
     *  places shows; from then on an empty list means none (review
     *  2026-12-13, C2-GLM: empty had meant "not known", so removing every
     *  favourite left a folder's members showing). */
    void setFavorites(const QStringList &favorites);

    /** The arrangement, for the store to save. */
    [[nodiscard]] const FavoritesFolderLogic::Layout &layout() const
    {
        return m_layout;
    }
    [[nodiscard]] QVariantList favoriteFolders() const;

    // --- Navigation (single level: top <-> one open folder) ---
    /** Show @p folderId's members; a no-op if it isn't a folder here. */
    Q_INVOKABLE void enterFolder(const QString &folderId);
    // From the layout, not the visible rows: inside an open folder, or with
    // grouping off, the rows are the members themselves. Only a member that
    // shows: one that is no favourite (unlinked in Kickoff) keeps its place
    // for when it comes back, but is in no folder until then - else "Add to
    // Folder" was greyed out for an app the user could not see there (QA1).
    [[nodiscard]] QString folderOfMember(const QString &sid) const override;
    /** The row of @p favoriteId in any spelling (canonicalId). */
    [[nodiscard]] int indexOfApp(const QString &favoriteId) const override;
    /** Back to the top level; a no-op already there. */
    Q_INVOKABLE void goBack();
    Q_INVOKABLE void resetToRoot();
    [[nodiscard]] bool canGoBack() const
    {
        return !m_openFolder.isEmpty();
    }
    [[nodiscard]] QString currentPath() const
    {
        return m_openFolder;
    }
    [[nodiscard]] QString currentFolderName() const;

    [[nodiscard]] bool groupingEnabled() const
    {
        return m_groupingEnabled;
    }
    void setGroupingEnabled(bool enabled);
    /** The apps the user hid. A hidden favourite does not show (nor a jump
     *  action of a hidden app) and is in no folder, but keeps its place and
     *  its favourite link: unhidden, it is back where it was (QA 2026-12-14,
     *  QA11). */
    void setHiddenApps(const QStringList &storageIds);
    [[nodiscard]] bool sortAlphabetically() const;
    void setSortAlphabetically(bool enabled);

    // --- User edits (each edits the layout and emits layoutEdited once) ---
    /** A new folder of @p sids at the first one's place; returns its id. */
    Q_INVOKABLE QString createFolderFromMembers(const QStringList &sids, const QString &name = {});
    // An empty, named folder (created from blank grid space) to drag apps into.
    Q_INVOKABLE QString createEmptyFolder(const QString &name = {});
    /** Move @p sid into @p folderId. A non-favourite (the UI favourites it in
     *  the same step) shows at once. */
    Q_INVOKABLE void addToFolder(const QString &folderId, const QString &sid);
    /** Take @p sid out of @p folderId, back to the top level after the folder. */
    Q_INVOKABLE void removeFromFolder(const QString &folderId, const QString &sid);
    /** Forget @p sid's place: the user unfavourited it here. */
    Q_INVOKABLE void forgetApp(const QString &sid);
    Q_INVOKABLE void renameFolder(const QString &folderId, const QString &name);
    // Show a folder in every activity (global) or only the current one.
    Q_INVOKABLE void setFolderGlobal(const QString &folderId, bool global);
    [[nodiscard]] Q_INVOKABLE bool isFolderGlobal(const QString &folderId) const;
    // Dissolve a folder: its members return to the top level in its place.
    Q_INVOKABLE void ungroupFolder(const QString &folderId);
    /** Move visible row @p fromRow to @p toRow at once (the keyboard). Returns
     *  whether it moved: a folded-out member (grouping off) does not. */
    Q_INVOKABLE bool moveEntry(int fromRow, int toRow);

    // --- Drag session ---
    /** Start dragging the entry at visible row @p row. Returns false (no
     *  session) for a row that cannot move: a folded-out member. */
    Q_INVOKABLE bool beginDrag(int row);
    /** Start dragging @p sid in from elsewhere (not a favourite yet): it shows
     *  at visible row @p row, or last. */
    Q_INVOKABLE bool beginDragNew(const QString &sid, int row = -1);
    /** Move the dragged entry to visible row @p row (live, animated). */
    Q_INVOKABLE void dragTo(int row);
    /** The visible row of the dragged entry, or -1. */
    [[nodiscard]] Q_INVOKABLE int dragRow() const;
    /** Keep the dragged entry where it is now: edits the layout once. */
    Q_INVOKABLE void commitDrag();
    /** Drop the session: the rows return to the layout as it was. */
    Q_INVOKABLE void cancelDrag();
    [[nodiscard]] bool isDragging() const
    {
        return m_session.active;
    }

Q_SIGNALS:
    // The user edited the arrangement: the store saves layout(). Never emitted
    // for an incoming change.
    void layoutEdited();
    // The arrangement changed, edited here or stored elsewhere.
    void foldersChanged();
    // Navigation level changed (entered/left a folder, or the open folder
    // dissolved while inside it).
    void pathChanged();
    // A new folder was just created (drag-fold, menu, or empty) - the UI prompts
    // for its name.
    void folderCreated(const QString &folderId);
    void groupingEnabledChanged();
    void sortAlphabeticallyChanged();
    void draggingChanged();

private:
    using Layout = FavoritesFolderLogic::Layout;

    // Where a visible row comes from: the index of its layout token, and for a
    // folder member (drilled in, or folded out with grouping off) its index in
    // that folder's member list, else -1.
    struct RowSource {
        int token = -1;
        int member = -1;
    };

    // Apply a user edit: the layout becomes @p next, the rows follow, and the
    // store is told once.
    void edit(const Layout &next);
    // The layout as the user sees it (favourites not yet placed appended):
    // what an edit applies to.
    [[nodiscard]] Layout seen() const;
    // The layout the rows show: the drag's copy while dragging.
    [[nodiscard]] Layout shown() const;
    // Whether @p sid shows: a favourite, pending, or anything while the
    // favourites are not known yet.
    [[nodiscard]] bool isShown(const QString &sid) const;
    // Build the rows (and each row's source) for @p layout.
    [[nodiscard]] QList<Row> buildRows(const Layout &arrangement, QList<RowSource> &sources) const;
    // The rows of what is shown - the one path every change takes (review
    // 2026-12-14, C5-DS = R1-GLM: a reorder and a drag step had copies).
    // @p movedFrom / @p movedTo: the row that moved, to animate it when
    // nothing else changed.
    void rebuildRows(int movedFrom = -1, int movedTo = -1);
    [[nodiscard]] static Row appRow(const QString &sid);
    // @p layout with visible row @p from moved to visible row @p to, or @p
    // layout itself when it cannot move (a folded-out member).
    [[nodiscard]] Layout moved(const Layout &arrangement, int from, int to) const;

    // Every id of @p arrangement in the one spelling (canonicalId).
    [[nodiscard]] Layout canonical(const Layout &arrangement) const;
    FavoriteId::MenuIdResolver m_menuIdOf;

    Layout m_layout;
    QStringList m_favorites;
    // As they came, to tell an unchanged list cheaply.
    QStringList m_rawFavorites;
    // Whether setFavorites() has been called: before, nothing is known.
    bool m_favoritesKnown = false;
    QSet<QString> m_favoriteSet;
    // Added through AppGrid, not yet listed by KActivities. An add that never
    // arrives (KActivities could not write) expires (review 2026-12-14
    // second round, C8-GLM).
    QSet<QString> m_pending;
    QTimer m_pendingExpiry;
    void markPending(const QString &sid);
    QSet<QString> m_hidden;
    QString m_openFolder;
    bool m_groupingEnabled = true;
    bool m_sortAlphabetically = false;
    // Source of each row in the current rows.
    QList<RowSource> m_rowSources;

    struct Session {
        bool active = false;
        Layout preview;
        QString sid; // the dragged app ("" for a folder)
        QString folderId; // the dragged folder
        bool isNew = false; // dragged in from elsewhere
    };
    Session m_session;
};
