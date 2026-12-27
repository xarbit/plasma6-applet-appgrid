/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include "favorites/appgridfavoritesmodel.h"
#include "favorites/favoritesstore.h"

#include <QObject>
#include <QTimer>

class LaunchStateStore;

/**
 * @brief The favourites of a launcher process, whole (#18, #243): what
 * KActivities lists, and the FavoritesStore that arranges it as appgridrc
 * keeps it.
 *
 * There only while a launcher has the favourites switched on (General -
 * Features): AppGridCore::favorites() makes it for the first that asks
 * and it goes with the last that holds it. Not there, nothing of it runs -
 * no KActivities client, no store. What is stored outside (KActivities,
 * appgridrc) stays, and is read again when it is made again.
 */
class FavoritesFeature : public QObject
{
    Q_OBJECT
public:
    /** Over @p launchState, which holds the arrangement and the hidden apps;
     *  it must outlive this. */
    explicit FavoritesFeature(LaunchStateStore *launchState);
    ~FavoritesFeature() override;

    /** The KActivities favourites, shared with Kicker/Kickoff. */
    [[nodiscard]] AppGridFavoritesModel *model()
    {
        return &m_model;
    }
    /** The favourites' one source of truth in the process. */
    [[nodiscard]] FavoritesStore *store()
    {
        return &m_store;
    }

private:
    // KActivities' list into the store (not while mirrorOrder() moves rows).
    void syncMembers();
    // 1.7's favourites, handed over by AppletMigration: into KActivities.
    void addLegacyFavorites();
    // The arrangement into AppGrid's own KActivities order.
    void mirrorOrder();
    // The arrangement, flat, as KActivities spells the ids.
    [[nodiscard]] QStringList storedOrder() const;

    LaunchStateStore *const m_launchState;
    AppGridFavoritesModel m_model;
    // KActivities, through m_model, says which there are; m_launchState how
    // they are arranged.
    FavoritesStore m_store{&m_model};
    QTimer m_orderMirror;
    bool m_mirroringOrder = false;
    // 1.7's favourites were handed to KActivities this session: once, not on
    // every pass while their links are on their way.
    bool m_legacyAdded = false;
};
