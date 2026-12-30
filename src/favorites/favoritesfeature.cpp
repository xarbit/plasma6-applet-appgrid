/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "favorites/favoritesfeature.h"

#include "apps/appresolver.h"
#include "common/appgridconstants.h"
#include "state/launchstatestore.h"

#include <algorithm>

FavoritesFeature::FavoritesFeature(LaunchStateStore *launchState)
    : m_launchState(launchState)
{
    // The store holds what KActivities lists and how appgridrc arranges
    // it, keyed as KActivities spells them. Each source -> store is a plain
    // read (a load, another launcher's save, KActivities' list); store ->
    // appgridrc happens only on arrangementEdited, a user edit here. An
    // incoming change is never echoed back.
    m_store.setMenuIdResolver(&AppGridFavoritesModel::menuIdOf);
    m_store.setStoredArrangement(m_launchState->favoriteArrangement());
    // Every edit made on what is stored now: another launcher process may
    // have saved since (#243); favoriteArrangementChanged brings it in.
    m_store.setFreshen([this]() {
        m_launchState->refresh();
    });
    const auto syncHidden = [this]() {
        m_store.setHidden(m_launchState->hiddenApps());
    };
    syncHidden();
    connect(m_launchState, &LaunchStateStore::hiddenAppsChanged, this, syncHidden);
    connect(m_launchState, &LaunchStateStore::favoriteArrangementChanged, this, [this]() {
        m_store.setStoredArrangement(m_launchState->favoriteArrangement());
    });
    // AppGrid's own KActivities order, as every KActivities client keeps one
    // (Kickoff, Kicker: a new one may start from it): the arrangement, flat,
    // one way (#243) - after the edit, on the next pass, once for a burst;
    // never inside the store's edit.
    m_orderMirror.setSingleShot(true);
    m_orderMirror.setInterval(0);
    connect(&m_orderMirror, &QTimer::timeout, this, &FavoritesFeature::mirrorOrder);
    connect(&m_store, &FavoritesStore::arrangementEdited, this, [this]() {
        m_launchState->setFavoriteArrangement(m_store.arrangement());
        m_orderMirror.start();
    });
    connect(&m_model, &AppGridFavoritesModel::enabledChanged, this, &FavoritesFeature::syncMembers);
    // 1.7's favourites, handed over by the migration: tried again whenever
    // KActivities' list is read (syncMembers) and as the hand-over lands.
    connect(m_launchState, &LaunchStateStore::legacyFavoritesChanged, this, &FavoritesFeature::addLegacyFavorites);
    connect(&m_model, &QAbstractItemModel::rowsInserted, this, &FavoritesFeature::syncMembers);
    connect(&m_model, &QAbstractItemModel::rowsRemoved, this, &FavoritesFeature::syncMembers);
    connect(&m_model, &QAbstractItemModel::rowsMoved, this, &FavoritesFeature::syncMembers);
    connect(&m_model, &QAbstractItemModel::modelReset, this, &FavoritesFeature::syncMembers);
    connect(&m_model, &QAbstractItemModel::layoutChanged, this, &FavoritesFeature::syncMembers);
    m_model.initForClient(QString(AppGrid::FavoritesClientId));
}

FavoritesFeature::~FavoritesFeature()
{
    // The members go before this object's QObject part: the KActivities
    // model's last resets would reach a store already gone. Cut them
    // first.
    disconnect(&m_model, nullptr, this, nullptr);
    // An edit just made, its order not yet in KActivities: now, not lost.
    if (m_orderMirror.isActive()) {
        m_model.setOrder(storedOrder());
    }
}

void FavoritesFeature::syncMembers()
{
    // KActivities' list, synchronously on every change, so an edit right
    // after an unfavourite already sees the shorter list - once KActivities
    // answers: before, an empty list says nothing, and the arrangement shows
    // as stored. Not while AppGrid moves its own rows (mirrorOrder): each
    // move is a rowsMoved, and each was a store update and a rebuild of
    // every view.
    if (m_model.enabled() && !m_mirroringOrder) {
        m_store.setMembers(m_model.favoriteIds());
        // Now what is a favourite is known: the ones 1.7 had, if any wait -
        // on the next pass, not inside the model's signal.
        if (!m_launchState->legacyFavorites().isEmpty()) {
            QMetaObject::invokeMethod(this, &FavoritesFeature::addLegacyFavorites, Qt::QueuedConnection);
        }
    }
}

void FavoritesFeature::addLegacyFavorites()
{
    // Once KActivities' list is read (syncMembers): before, what is a
    // favourite is not known - one would look new, go to the end and out of
    // its folder. Every one at the end, in 1.7's order; one that is a
    // favourite already stays where it is (FavoritesStore::add). Not while
    // AppGrid moves its own rows.
    const QStringList ids = m_launchState->legacyFavorites();
    if (ids.isEmpty() || !m_model.enabled() || !m_store.membersKnown() || m_mirroringOrder) {
        return;
    }
    QList<FavoriteKey> keys;
    for (const QString &id : ids) {
        keys.append(m_store.keyOf(id));
    }
    if (!m_legacyAdded) {
        m_store.add(keys, {});
        m_legacyAdded = true;
    }
    // Forgotten once KActivities lists them all (this runs again on each
    // change of its list): forgotten as the links went out, a link that
    // failed was never tried again. One that never comes keeps them for the
    // next start, which tries once more. Not one that is gone - an app
    // uninstalled since 1.7: the favourites list never shows it, so it
    // kept them all, and every start added back the ones the user had
    // removed since.
    if (std::all_of(keys.cbegin(), keys.cend(), [this](const FavoriteKey &key) {
            return m_store.isFavorite(key) || !AppResolver::resolve(key.stored()).isValid();
        })) {
        m_launchState->forgetLegacyFavorites();
    }
}

QStringList FavoritesFeature::storedOrder() const
{
    QStringList order;
    for (const FavoriteKey &key : m_store.order()) {
        order.append(key.stored());
    }
    return order;
}

void FavoritesFeature::mirrorOrder()
{
    const QStringList order = storedOrder();
    m_mirroringOrder = true;
    m_model.setOrder(order);
    m_mirroringOrder = false;
    syncMembers(); // once, for all the moves
}
