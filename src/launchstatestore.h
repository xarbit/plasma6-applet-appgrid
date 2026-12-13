/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include "launchbookkeeping.h"

#include <KConfigWatcher>
#include <KSharedConfig>
#include <QObject>
#include <QStringList>
#include <QVariantList>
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
 * This store keeps them in one file — appgridrc, the [General] group, the same
 * keys the daemon already wrote — so every variant and the daemon read and write
 * the same list. A KConfigWatcher re-reads the file when another process or
 * applet instance changes it, so a hide in one launcher shows up live in the
 * rest. Writes are coalesced into a debounced save.
 *
 * Favourites are NOT here: they already live in the system-wide KActivities
 * stats database (KAStatsFavoritesModel), which is global by construction.
 */
class LaunchStateStore : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QStringList hiddenApps READ hiddenApps WRITE setHiddenApps NOTIFY hiddenAppsChanged)
    Q_PROPERTY(QStringList recentApps READ recentApps WRITE setRecentApps NOTIFY recentAppsChanged)
    Q_PROPERTY(QVariantMap launchCounts READ launchCounts WRITE setLaunchCounts NOTIFY launchCountsChanged)
    // Favourites folders (issue #18): an AppGrid-only grouping over the shared
    // KAStats favourites. The favourites themselves stay in KAStats; only the
    // folder definitions + top-level order live here, shared across variants.
    Q_PROPERTY(QVariantList favoriteFolders READ favoriteFolders NOTIFY favoriteArrangementChanged)
    Q_PROPERTY(QStringList favoriteLayout READ favoriteLayout NOTIFY favoriteArrangementChanged)

public:
    /** @p config defaults to appgridrc; injectable so tests can point at a
     *  scratch file. */
    explicit LaunchStateStore(const KSharedConfig::Ptr &config = {}, QObject *parent = nullptr);
    /** Writes what is still waiting for the debounced save. */
    ~LaunchStateStore() override;

    [[nodiscard]] QStringList hiddenApps() const;
    [[nodiscard]] QStringList recentApps() const;
    [[nodiscard]] QVariantMap launchCounts() const;
    [[nodiscard]] QVariantList favoriteFolders() const;
    [[nodiscard]] QStringList favoriteLayout() const;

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
     *  front of the recents, capped at @p maxRecent, and its count goes up. */
    void recordLaunch(const QString &key, int maxRecent);
    /** The favourites arrangement (folders + top-level order) the user edited:
     *  stored and saved together, so no half of it is ever written alone. */
    void setFavoriteArrangement(const QVariantList &folders, const QStringList &layout);

    /** Scope folders/layout to @p activityId (per-activity folders). Flushes the
     *  outgoing activity's pending edits, then loads the new activity's layout,
     *  falling back to the shared legacy layout until that activity diverges. The
     *  id is fed from the controller's KActivities consumer, so this class stays
     *  KConfig-only. */
    void setActivity(const QString &activityId);

    /** Drop [Folders][<id>] groups for activities no longer in @p activityIds
     *  (deleted in Plasma), so stale per-activity layouts don't accumulate. A
     *  no-op when @p activityIds is empty (KActivities not ready yet). */
    void pruneActivities(const QStringList &activityIds);

    /** Seed any empty key from a variant's old per-applet config (panel upgrade).
     *  @p counts is the on-disk "storageId=count" StringList. Writes only the
     *  keys still absent from the file, so the first launcher to migrate wins and
     *  later ones don't clobber the shared list. Returns true if anything moved. */
    bool migrateFrom(const QStringList &hidden, const QStringList &recent, const QStringList &counts);

Q_SIGNALS:
    void hiddenAppsChanged();
    void recentAppsChanged();
    void launchCountsChanged();
    // The stored arrangement changed: loaded for another activity, or saved by
    // another launcher (not for setFavoriteArrangement() itself).
    void favoriteArrangementChanged();

private:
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

    // launchCounts persists as a "storageId=count" StringList (the on-disk form
    // the daemon already used); convert at the file boundary.
    [[nodiscard]] static QVariantMap countsFromList(const QStringList &list);
    [[nodiscard]] static QStringList countsToList(const QVariantMap &map);

    KSharedConfig::Ptr m_config;
    KConfigWatcher::Ptr m_watcher;
    QTimer *m_saveTimer = nullptr;
    // Coalesces the per-group configChanged burst into a single reparse+reload.
    QTimer *m_reloadTimer = nullptr;

    LaunchBookkeeping m_book;
    QVariantList m_favoriteFolders;
    QStringList m_favoriteLayout;
    // Current activity id; folders/layout are scoped to it. Empty = the shared
    // legacy layout (the only state single-activity users ever see).
    QString m_activity;

    // What this process last read from or wrote to the file, per key. save()
    // writes only the keys that differ from it: the other launcher shares the
    // file, and rewriting an unchanged key would put back its old value over
    // the other process's change.
    QStringList m_savedHidden;
    QStringList m_savedRecent;
    QStringList m_savedCounts;
    QVariantList m_savedFolders;
    QStringList m_savedLayout;
};
