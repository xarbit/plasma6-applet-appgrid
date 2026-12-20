/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include "favorites/favoritekey.h"
#include "favorites/favoritesfolderlogic.h"

#include <QDeadlineTimer>
#include <QHash>
#include <QList>
#include <QObject>

#include <QSet>
#include <QTimer>
#include <functional>

/**
 * What the store asks of the favourites' membership store, KActivities: the
 * only side of it that writes there. A request; KActivities answers by
 * listing the favourites again (FavoritesStore::setMembers).
 */
class FavoritesBackend
{
public:
    virtual ~FavoritesBackend() = default;
    /** Make @p key a favourite. */
    virtual void link(const FavoriteKey &key) = 0;
    /** Make @p key no favourite, in every spelling it is stored in. */
    virtual void unlink(const FavoriteKey &key) = 0;
    /** Pin @p key to exactly @p activityIds; empty: every activity. */
    virtual void pinToActivities(const FavoriteKey &key, const QStringList &activityIds) = 0;
};

/**
 * @brief The favourites' one source of truth in a process (#243).
 *
 * Two stores feed it, each the truth of its part: KActivities says which
 * favourites there are (setMembers, shared with Kickoff, per activity), the
 * launcher's state file how AppGrid arranges them - folders and order
 * (setStoredArrangement). Everything else in the launcher - the favourites
 * grid, the app list, the menus - reads this, and every change of the
 * favourites goes through it; nothing keeps a copy of its own.
 *
 * The rules, one place each (the owner's decisions of 2026-12-18):
 *  - every id that comes in is made one FavoriteKey, whatever its spelling;
 *  - nothing is stored without KActivities' confirmation: an add and where
 *    it goes are a preview (shown(), not arrangement()), stored when
 *    KActivities lists the favourite, dropped without a trace if it does
 *    not within the expiry; listed later still, it is a favourite like any
 *    other, at the top level's end;
 *  - removed here, a favourite is unlinked and loses its place at once,
 *    hidden until KActivities drops it (back, unplaced, if it never does);
 *    no longer listed for another reason (Kickoff, a deleted file), it keeps
 *    its place for when it comes back;
 *  - a hidden app keeps its place and its link, and does not show;
 *  - a folder stays until the user dissolves it.
 */
class FavoritesStore : public QObject
{
    Q_OBJECT

public:
    using Layout = FavoritesFolderLogic::Layout;

    /** Where an added favourite goes: into @c folderId at its member index
     *  @c at, or at the top-level index @c at; -1 is the end. */
    struct Placement {
        QString folderId;
        int at = -1;
    };

    /** @p backend is not owned and must outlive the store. */
    explicit FavoritesStore(FavoritesBackend *backend, QObject *parent = nullptr);

    /** The menu's ids, for the keys (FavoriteKeys). */
    void setMenuIdResolver(FavoriteId::MenuIdResolver resolver);
    /** The key of @p anySpelling. */
    [[nodiscard]] FavoriteKey keyOf(const QString &anySpelling) const;
    /** How long an add waits for KActivities, and a removal for it to drop
     *  the favourite (5 s). */
    void setPendingExpiry(int milliseconds);
    /** Called before every change made here, to bring the stored
     *  arrangement up to date first (another launcher process may have
     *  saved since: LaunchStateStore::refresh). Each change is then made on
     *  what is stored, not on an older copy, and none undoes another's
     *  (#243). */
    void setFreshen(std::function<void()> callback);

    // --- What the sources say ---
    /** The favourites as KActivities lists them, in its order, any spelling.
     *  The first call makes them known. */
    void setMembers(const QStringList &resources);
    /** The arrangement as stored (the load, another launcher's save). */
    void setStoredArrangement(const Layout &stored);
    /** The apps the user hid, by storage id. */
    void setHidden(const QStringList &storageIds);

    // --- What there is ---
    /** Whether KActivities has said which favourites there are. */
    [[nodiscard]] bool membersKnown() const
    {
        return m_known;
    }
    /** @p key is a favourite KActivities lists (and not being removed). */
    [[nodiscard]] bool isFavorite(const FavoriteKey &key) const;
    /** @p key shows: a favourite or an add on its way, not hidden, not being
     *  removed. Before KActivities answers, all that is arranged shows. */
    [[nodiscard]] bool isShown(const FavoriteKey &key) const;
    /** The arrangement as stored: confirmed favourites only. */
    [[nodiscard]] const Layout &arrangement() const
    {
        return m_arrangement;
    }
    /** The arrangement as it shows: the stored one, the favourites it does
     *  not place yet after it, and the adds on their way where they go. */
    [[nodiscard]] Layout shown() const;
    /** The favourites in the stored arrangement's order, flat: the top
     *  level's, a folder's members where the folder is - the order to
     *  mirror into KActivities. */
    [[nodiscard]] QList<FavoriteKey> order() const;
    /** The folder @p key shows in; empty for none. */
    [[nodiscard]] QString folderOf(const FavoriteKey &key) const;
    /** The favourites, in KActivities' order. */
    [[nodiscard]] QList<FavoriteKey> members() const;

    // --- What the user does (each one step) ---
    /** Make @p keys favourites, placed at @p where. A favourite already
     *  moves there at once (one already in that folder stays where it is;
     *  with no place given, it stays put); a new one is linked and shown
     *  there, and stored there when KActivities lists it. */
    void add(const QList<FavoriteKey> &keys, const Placement &where);
    /** Make @p key no favourite: unlinked, its place forgotten. */
    void remove(const FavoriteKey &key);
    /** @p key was unfavourited by another way here (its unlink already
     *  asked): its place forgotten, hidden until KActivities drops it. */
    void forget(const FavoriteKey &key);
    /** Pin @p key to exactly @p activityIds (empty: every activity),
     *  through the backend - KActivities keeps it; a key not yet a
     *  favourite here becomes one there. Pinned away from the current
     *  activity it leaves the list here and keeps its place, as
     *  unfavourited elsewhere; back, it is there again. */
    void pinToActivities(const FavoriteKey &key, const QStringList &activityIds);
    /** A new folder of @p keys at the first one's place; its id. Those not
     *  favourites yet join it when KActivities lists them. */
    QString createFolder(const QList<FavoriteKey> &keys, const QString &name);
    /** A new, empty folder; its id. */
    QString createEmptyFolder(const QString &name);
    void removeFromFolder(const QString &folderId, const FavoriteKey &key);
    void rename(const QString &folderId, const QString &name);
    void setFolderGlobal(const QString &folderId, bool global);
    /** Dissolve the folder: its members take its place. */
    void ungroup(const QString &folderId);
    /** Store @p next, a reorder of shown(): the same favourites and folders
     *  in another order (an add still waiting may be in it; it keeps
     *  waiting). Anything else is refused (false). */
    bool arrange(const Layout &next);

Q_SIGNALS:
    /** What shows changed, for any reason. */
    void changed();
    /** The user changed the arrangement: store arrangement(). Never for what
     *  came in from a source. */
    void arrangementEdited();

private:
    struct Pending {
        FavoriteKey key;
        Placement where;
        QDeadlineTimer deadline;
    };

    // Every id of @p layout made its key.
    [[nodiscard]] Layout canonical(const Layout &layout) const;
    // The stored arrangement with the favourites it does not place yet after
    // it: what a user edit applies to.
    [[nodiscard]] Layout base() const;
    // @p layout with @p key placed at @p where.
    [[nodiscard]] static Layout placed(const Layout &layout, const FavoriteKey &key, const Placement &where);
    [[nodiscard]] bool isHidden(const FavoriteKey &key) const;
    [[nodiscard]] bool isPending(const FavoriteKey &key) const;
    // A user edit: store @p next.
    void edit(const Layout &next);
    // Drop what waited too long; plan the next sweep.
    void sweep();
    void planSweep();

    FavoritesBackend *const m_backend;
    FavoriteKeys m_keys;
    int m_expiryMs = 5000;
    bool m_known = false;
    QList<FavoriteKey> m_members;
    QSet<FavoriteKey> m_memberSet;
    Layout m_arrangement;
    QList<Pending> m_pending;
    QHash<FavoriteKey, QDeadlineTimer> m_removing;
    QSet<QString> m_hidden;
    QTimer m_sweep;
    std::function<void()> m_freshen;
    bool m_freshening = false;
    // Bring the stored arrangement up to date (setFreshen).
    void freshen();
    // @p fresh in the order of @p order: its tokens and folder members
    // where @p order has them, the rest after; names and flags @p fresh's.
    [[nodiscard]] static Layout reordered(const Layout &fresh, const Layout &order);
};
