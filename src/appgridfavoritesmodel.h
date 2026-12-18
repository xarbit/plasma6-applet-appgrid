/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include "favoritesstore.h"
#include "filterproxymodel.h"

#include <QSet>
#include <QUrl>

class QTimer;

namespace KActivities
{
class Consumer;
namespace Stats
{
class ResultModel;
class ResultWatcher;
}
}

/**
 * @brief AppGrid's own KActivities favourites model.
 *
 * A thin proxy over KActivities::Stats::ResultModel (the public lib Kicker's
 * KAStatsFavoritesModel is built on), reading and writing the SAME shared
 * favourites store — the applications and documents favourites agents, the
 * global activity, ordered by the AppGrid client id — so favourites stay in
 * lockstep with Kickoff/Kicker and need no migration.
 *
 * Owning the model (rather than importing org.kde.plasma.private.kicker) buys
 * two things: it drops the private QML dependency, and it lets us decide how an
 * id is stored. KAStatsFavoritesModel normalises "applications:<id>?action=<a>"
 * down to the bare app, which is why a jump-list action favourite never
 * persisted; here we keep the action id verbatim (see FavoriteId::normalized),
 * so it survives reloads as its own resource (#64).
 *
 * The QML surface mirrors what the favourites UI already called on the Kicker
 * model — including answering @c favoriteId at Kicker's role number (259) — so
 * the consumers (FavoritesManager, favoritevisual.js, GridPanel) are unchanged.
 *
 * A favourite whose app is gone (uninstalled) is filtered out of the view, the
 * same way Kicker hides it. The KActivities link is left in place — the favourite
 * comes back if the app is reinstalled — so this is non-destructive.
 */
class ActivityNames;

class AppGridFavoritesModel : public FilterProxyModel, public FavoritesBackend
{
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY countChanged)
    Q_PROPERTY(bool enabled READ enabled NOTIFY enabledChanged)

public:
    enum Roles {
        // Kicker::FavoriteIdRole. Kept identical so the existing QML reads our
        // favourite id at the same role it probed on the Kicker model.
        FavoriteIdRole = 259,
    };

    explicit AppGridFavoritesModel(QObject *parent = nullptr);
    ~AppGridFavoritesModel() override;

    [[nodiscard]] int count() const;
    /** True once kactivitymanagerd is running and the store is readable. */
    [[nodiscard]] bool enabled() const;

    /** Build (or rebuild) the backing query for @p clientId — the ordering
     *  scope shared across AppGrid variants. */
    void initForClient(const QString &clientId);

    /** The shown favourites as the app models key them (FavoriteId::plainIds),
     *  in order. */
    [[nodiscard]] QStringList favoriteIds() const;

    [[nodiscard]] Q_INVOKABLE bool isFavorite(const QString &id) const;
    /** Add @p id as a favourite, last once the asynchronous link surfaces.
     *  Not for QML: QML changes the favourites through FavoritesStore
     *  (FavoritesGroupedModel), the one way (#243). */
    void addFavorite(const QString &id);
    /** Make AppGrid's own KActivities order (this client's, as every
     *  KActivities client keeps one: Kickoff, Kicker) @p storedIds - the
     *  arrangement mirrored, never read back (#243). Only rows out of place
     *  move. */
    void setOrder(const QStringList &storedIds);
    void removeFavorite(const QString &id);

    // --- FavoritesBackend: FavoritesStore's way to KActivities (#243) ---
    /** addFavorite(@p key). */
    void link(const FavoriteKey &key) override;
    /** Unlink @p key in every spelling it is stored in; no favoriteRemoved:
     *  the store asked, and knows. */
    void unlink(const FavoriteKey &key) override;
    /** setLinkedActivities(@p key, @p activityIds). */
    void pinToActivities(const FavoriteKey &key, const QStringList &activityIds) override;

    // --- Per-activity favourites (the Kicker "Show in Favorites" submenu) ---
    // The activity links live in the shared KActivities store, so every AppGrid
    // variant agrees without any config plumbing.
    /** Every activity (running or stopped) as [{id, name}] for the activity submenu. */
    [[nodiscard]] Q_INVOKABLE QVariantList activities() const;
    /** Activities @p id is pinned to; an empty list means all activities. */
    [[nodiscard]] Q_INVOKABLE QStringList linkedActivitiesFor(const QString &id) const;
    /** Pin @p id to exactly @p activityIds; an empty list means all
     *  activities. Not for QML: through FavoritesStore (#243). */
    void setLinkedActivities(const QString &id, const QStringList &activityIds);

    [[nodiscard]] QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    [[nodiscard]] QHash<int, QByteArray> roleNames() const override;

    /** The stored form of @p id: action ids verbatim, plain apps by their
     *  menu id, a local document by its cleaned absolute path. Never touches
     *  the file: it runs on the GUI thread, per row and per delegate. */
    [[nodiscard]] static QString storeId(const QString &id);
    /** The menu id KService gives an app, for storeId(): the folder layout
     *  makes its ids the same way (FavoritesGroupedModel::setMenuIdResolver). */
    [[nodiscard]] static QString menuIdOf(const QString &storageId);

    /** Check the document favourites' files again, in the background: one
     *  deleted or trashed leaves the favourites (its link kept, so it comes
     *  back with the file), one restored returns. The launcher calls it on
     *  every open (#243). */
    Q_INVOKABLE void recheckFiles();

Q_SIGNALS:
    /**
     * removeFavorite() unlinked @p storageIds: the bare ids, every spelling
     * the favourite was stored in. The controller takes them out of the folder
     * layout, so no unfavourite path - QML's or C++'s - leaves a folder member
     * behind that is no favourite (QA 2026-12-14, QA1).
     */
    void favoriteRemoved(const QStringList &storageIds);
    void countChanged();
    void enabledChanged();

protected:
    // Hide favourites whose app no longer resolves (uninstalled).
    [[nodiscard]] bool filterAcceptsRow(int sourceRow, const QModelIndex &sourceParent) const override;

private:
    [[nodiscard]] QString resourceAt(const QModelIndex &index) const;
    [[nodiscard]] QString resourceForSourceRow(int sourceRow, const QModelIndex &sourceParent) const;
    // Every stored form of the favourite @p id (see FavoriteId::variantsOf),
    // across all source rows, including the ones filtered out of view.
    [[nodiscard]] QStringList storedVariants(const QString &id) const;
    // Every link of @p resource gone (the global one, each activity's).
    void unlinkEverywhere(const QString &resource);
    // Unlink @p id in every stored spelling and hide it until KActivities
    // drops it; the bare ids unlinked.
    QStringList unlinkAllVariants(const QString &id);
    // Optimistically show/hide @p resource ahead of the async KActivities change
    // the ResultModel doesn't reliably reflect. Re-filters only on a real change.
    void setResourceHidden(const QString &resource, bool hidden);

    KActivities::Consumer *const m_consumer;
    // The "Show in Favorites" submenu's activities.
    ActivityNames *const m_activityNames;
    KActivities::Stats::ResultModel *m_results = nullptr;
    // Watches the same favourites query for cross-process link/unlink: the
    // ResultModel doesn't drop a row on unlink, so a removal in one launcher
    // variant wouldn't otherwise reach the other.
    KActivities::Stats::ResultWatcher *m_watcher = nullptr;
    // Coalesces the watcher's reload signals into one rebuild.
    QTimer *m_reloadTimer = nullptr;
    QString m_clientId;
    // Resources hidden the instant removeFavorite() runs. KActivities' ResultModel
    // does not reliably drop a linked row when it is unlinked (Kicker rolled its
    // own model for the same reason), so the view would otherwise only refresh on
    // reload. Filtered out until the real removal lands or the id is re-added.
    QSet<QString> m_pendingRemovals;
    // The shown favourites' stored forms, for isFavorite(): built on the
    // first ask after a change of the rows. It walked every row with a
    // KService lookup per call, per result row and per tile (review
    // 2026-12-14 second round, C5-DS).
    mutable QSet<QString> m_shownIds;
    mutable bool m_shownIdsValid = false;
};
