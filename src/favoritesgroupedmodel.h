/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include "abstractgroupedmodel.h"
#include "favoritesfolderlogic.h"
#include "favoritesstore.h"

#include <memory>

#include <QVariantList>

/**
 * @brief The favourites tab: a view of the FavoritesStore, with folders
 * (issue #18).
 *
 * It keeps no favourites of its own (#243): what there is and how it is
 * arranged are the store's, and every edit made here is the store's to
 * make. This adds only what a view has - the open folder, folders shown as
 * tiles or folded out, the order by name, and a drag:
 *  - a drag is a session on a copy of what shows (beginDrag/dragTo, then
 *    commitDrag or cancelDrag): the rows follow the cursor, and only a commit
 *    goes to the store - a reorder (FavoritesStore::arrange), or an app
 *    dragged in from elsewhere added where it was dropped. A drag that
 *    never ends changes nothing.
 *
 * setStore() names the store; without one the model keeps one of its own
 * that links nothing (a model on its own, in the tests). The input setters
 * below pass on to the store.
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

    /** Show @p store (not owned; it must outlive the model). */
    void setStore(FavoritesStore *next);
    [[nodiscard]] FavoritesStore *store() const
    {
        return m_store;
    }

    // --- Inputs, passed on to the store ---
    /** FavoritesStore::setMenuIdResolver. */
    void setMenuIdResolver(FavoriteId::MenuIdResolver resolver);
    /** @p sid as its FavoriteKey (FavoritesStore::keyOf). */
    [[nodiscard]] QString canonicalId(const QString &sid) const;
    /** FavoritesStore::setStoredArrangement. */
    void setStoredLayout(const FavoritesFolderLogic::Layout &arrangement);
    /** FavoritesStore::setMembers: until the first call they are not known,
     *  and everything arranged shows; then an empty list means none. */
    void setFavorites(const QStringList &favorites);

    /** The arrangement as stored (FavoritesStore::arrangement). */
    [[nodiscard]] const FavoritesFolderLogic::Layout &layout() const
    {
        return m_store->arrangement();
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
    /** The apps the user hid (FavoritesStore::setHidden). A hidden favourite
     *  does not show and is in no folder, but keeps its place and its
     *  favourite link: unhidden, it is back where it was (QA 2026-12-14,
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

    // --- Favourites, for QML: the one way to change them (#243) ---
    /** Whether @p id is a favourite (FavoritesStore::isFavorite). */
    [[nodiscard]] Q_INVOKABLE bool isFavorite(const QString &id) const;
    /** Favourite @p ids not yet favourites, after the arrangement. */
    Q_INVOKABLE void addFavorites(const QStringList &ids);
    /** Unfavourite @p id here: unlinked, its place forgotten. */
    Q_INVOKABLE void removeFavorite(const QString &id);
    /** Pin the favourite @p id to exactly @p activityIds; empty: every
     *  activity (FavoritesStore::pinToActivities). */
    Q_INVOKABLE void pinToActivities(const QString &id, const QStringList &activityIds);
    /** The favourite @p url, dropped from another program, is
     *  (FavoriteId::ofDroppedUrl); empty for none. */
    [[nodiscard]] Q_INVOKABLE QString dropIdOf(const QString &url) const;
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
    // The user edited the arrangement (FavoritesStore::arrangementEdited).
    // Never emitted for an incoming change.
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

    // The store's arrangement as it shows: what an edit applies to.
    [[nodiscard]] Layout seen() const;
    // The layout the rows show: the drag's copy while dragging.
    [[nodiscard]] Layout shown() const;
    // Whether @p sid shows (FavoritesStore::isShown), or is the app a drag
    // brings in.
    [[nodiscard]] bool isShown(const QString &sid) const;
    [[nodiscard]] FavoriteKey keyOf(const QString &sid) const;
    // The store changed: the rows follow (a move, when one is on its way).
    void storeChanged();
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

    // The store of a model on its own: links nothing.
    class NoBackend : public FavoritesBackend
    {
    public:
        void link(const FavoriteKey &) override
        {
        }
        void unlink(const FavoriteKey &) override
        {
        }
        void pinToActivities(const FavoriteKey &, const QStringList &) override
        {
        }
    };
    NoBackend m_noBackend;
    std::unique_ptr<FavoritesStore> m_ownStore;
    FavoritesStore *m_store = nullptr;
    QMetaObject::Connection m_storeChanged;
    QMetaObject::Connection m_storeEdited;
    // A keyboard move on its way to the store: animated when it lands.
    int m_movingFrom = -1;
    int m_movingTo = -1;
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
