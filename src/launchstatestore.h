/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include "favoritesfolderlogic.h"
#include "launchbookkeeping.h"

#include <KConfigWatcher>
#include <KSharedConfig>
#include <QObject>
#include <QStringList>
#include <QVariantMap>

class QTimer;

/**
 * @brief The single, shared persistence for per-user launch state.
 *
 * Hidden apps, the recents list and the
 * per-app launch counts are user-global data — "which apps I've hidden", not a
 * property of one panel icon. Historically each surface persisted them in its
 * own config (every panel applet in its own desktop-appletsrc entry, the daemon
 * in appgridrc), so the panel and center variants drifted apart.
 *
 * This store keeps them in two shared files, every variant and the daemon
 * reading and writing the same ones, split the KDE way:
 *  - configuration, what the user set up: the hidden apps and the favourites
 *    folders, in appgridrc (~/.config);
 *  - state, what use accumulates: the recents and the launch counts, in
 *    appgridstaterc (~/.local/state, KSharedConfig::openStateConfig).
 * A KConfigWatcher (on the state file, opened by its absolute path, a
 * KDirWatch) on each re-reads it when another process or applet
 * instance changes it, so a hide in one launcher shows up live in the rest.
 * Writes are coalesced into a debounced save.
 *
 * The favourites themselves are not here: they are KActivities links
 * (AppGridFavoritesModel), shared with Kickoff. What AppGrid adds to them -
 * their order and folders (favoriteArrangement()) - is.
 */
class LaunchStateStore : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QStringList hiddenApps READ hiddenApps WRITE setHiddenApps NOTIFY hiddenAppsChanged)
    // Read-only to QML: only the owner records launches; a client writing a
    // stale copy back would drop the launches made since (review 2026-12-13,
    // C17-DS).
    Q_PROPERTY(QStringList recentApps READ recentApps NOTIFY recentAppsChanged)
    Q_PROPERTY(QVariantMap launchCounts READ launchCounts NOTIFY launchCountsChanged)
    // The user has swiped out of a folder once, or closed the hint telling
    // them they can: the hint is not shown again, in any launcher.
    Q_PROPERTY(bool swipeBackLearned READ swipeBackLearned NOTIFY swipeBackLearnedChanged)

public:
    /** @p config defaults to appgridrc and @p state to appgridstaterc; both are
     *  injectable for tests. A @p config given without a @p state holds the
     *  state too, so a scratch config keeps everything scratch. */
    explicit LaunchStateStore(const KSharedConfig::Ptr &config = {}, const KSharedConfig::Ptr &state = {}, QObject *parent = nullptr);
    /** Writes what is still waiting for the debounced save. */
    ~LaunchStateStore() override;

    [[nodiscard]] QStringList hiddenApps() const;
    [[nodiscard]] QStringList recentApps() const;
    [[nodiscard]] QVariantMap launchCounts() const;
    [[nodiscard]] bool swipeBackLearned() const
    {
        return m_swipeBackLearned;
    }
    /** The swipe-back hint has done its job: stored at once, for good. */
    Q_INVOKABLE void learnSwipeBack();
    /** The favourites arrangement (issue #18): the folders and the top-level
     *  order, an AppGrid-only grouping over the shared KActivities favourites,
     *  for the current activity. */
    [[nodiscard]] FavoritesFolderLogic::Layout favoriteArrangement() const
    {
        return m_arrangement;
    }

    void setHiddenApps(const QStringList &list);
    void setRecentApps(const QStringList &list);
    void setLaunchCounts(const QVariantMap &counts);

    /** The hidden / recent / launch-count state with its fast lookups, for
     *  the filter and sort hot paths. */
    [[nodiscard]] const LaunchBookkeeping &book() const
    {
        return m_book;
    }
    /** Hide @p storageId; no-op if empty or already hidden. */
    void hide(const QString &storageId);
    void unhide(const QString &storageId);
    /** @p key (an app, or one of its actions) was launched: it goes to the
     *  front of the recents and its count goes up. The recents keep the last
     *  RecentHistoryLength launches, whatever a view shows of them. */
    void recordLaunch(const QString &key);

    /** The most recents a row shows (the setting's range ends there). */
    static constexpr int RecentRowMax = 30;
    /** How many recent launches are kept: more than a row shows, as some of
     *  them are not shown (hidden, uninstalled, favourites left out) - at
     *  the row's maximum a full row came out short (review 2026-12-14 second
     *  round, C14-DS). */
    static constexpr int RecentHistoryLength = 2 * RecentRowMax;
    /** The arrangement the user edited: stored and saved together, so no half
     *  of it is ever written alone - and at once, not after the debounce:
     *  another launcher process reads it before its own next edit (#243). */
    void setFavoriteArrangement(const FavoritesFolderLogic::Layout &arrangement);
    /** Read both files again now, as when another launcher's save is
     *  noticed - for an edit to be made on what is stored (#243). Emits
     *  what changed. */
    void refresh();

    /** Scope folders/layout to @p activityId (per-activity folders). Flushes the
     *  outgoing activity's pending edits, then loads the new activity's layout,
     *  starting from the global order until that activity's first edit. The
     *  id is fed from the controller's KActivities consumer, so this class stays
     *  KConfig-only. */
    void setActivity(const QString &activityId);

    /** As setActivity(), from ActivityScope: @p known false means the scope is
     *  per-activity but which activity is not known yet. Folder edits are then
     *  not written - the shared layout is not the activity's - and when the
     *  activity arrives its own layout replaces them (they were made on a view
     *  without its folders). */
    void setScope(const QString &activityId, bool known);

    /** Drop [Folders][<id>] groups for activities no longer in @p activityIds
     *  (deleted in Plasma), so stale per-activity layouts don't accumulate. A
     *  no-op when @p activityIds is empty (KActivities not ready yet). */
    void pruneActivities(const QStringList &activityIds);

Q_SIGNALS:
    void hiddenAppsChanged();
    void recentAppsChanged();
    void launchCountsChanged();
    void swipeBackLearnedChanged();
    // The recents and/or the launch counts changed, once per event: a launch
    // changes both, a save from another process either or both. What the
    // views react to - recentAppsChanged and launchCountsChanged stay the
    // properties' notifiers - so one event is one re-filter, not two (review
    // 2026-12-14, B6-GLM).
    void usageChanged(bool recents, bool counts);
    // The stored arrangement changed: loaded for another activity, or saved by
    // another launcher (not for setFavoriteArrangement() itself).
    void favoriteArrangementChanged();

private:
    // One-time moves of an older layout: the recents and launch counts out of
    // appgridrc into the state file, the folders out of JSON strings into
    // their own groups.
    void migrate();
    void load();
    // Read folders + layout for the current activity: global defs from [General]
    // plus this activity's local defs/order. Split out so setActivity() reuses it.
    void loadFolders();
    // Persist folders: global defs to [General], local defs + order to the
    // activity group (or everything to [General] when scoping is off).
    void saveFolders();
    void scheduleSave();
    void save();
    // Re-read after an external change and emit only the keys that moved.
    void reloadFromExternalChange();

    // The pre-release form of the launch counts, a "storageId=count" list.
    [[nodiscard]] static QVariantMap countsFromList(const QStringList &list);

    KSharedConfig::Ptr m_config;
    KSharedConfig::Ptr m_state;
    // Follow @p config's changes by another process: KConfigWatcher, or the
    // file on disk when it was opened by an absolute path.
    KConfigWatcher::Ptr watch(const KSharedConfig::Ptr &config);
    KConfigWatcher::Ptr m_watcher;
    KConfigWatcher::Ptr m_stateWatcher;
    QTimer *m_saveTimer = nullptr;
    // Coalesces the per-group configChanged burst into a single reparse+reload.
    QTimer *m_reloadTimer = nullptr;

    LaunchBookkeeping m_book;
    FavoritesFolderLogic::Layout m_arrangement;
    bool m_swipeBackLearned = false;
    // Current activity id; folders/layout are scoped to it. Empty = the shared
    // legacy layout (the only state single-activity users ever see).
    QString m_activity;
    bool m_scopeKnown = true;

    // What this process last read from or wrote to the file. save() writes
    // only what differs from it - the hidden apps, the recents and each
    // launch count per key; the folders as one set, rewritten whole when any
    // of them changed: the other launcher shares the file, and rewriting an
    // unchanged key would put back its old value over the other process's
    // change.
    QStringList m_savedHidden;
    QStringList m_savedRecent;
    QHash<QString, int> m_savedCounts;
    FavoritesFolderLogic::Layout m_savedArrangement;
};
