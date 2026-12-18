/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Favourite add/remove/toggle for the views, over the favourites model
    (FavoritesGroupedModel), the one way QML changes the favourites: it
    passes every change to the controller's FavoritesStore (#243). This
    file only routes the user's actions.
*/

import QtQuick

import "../js/favoriteid.js" as FavoriteId
import "../js/favoritetoggle.js" as FavoriteToggle

Item {
    id: manager

    // --- Inputs ---

    // AppGridFavoritesModel from the controller, read only: the per-activity
    // links and the favourites' rows. Never written to from QML.
    property var sharedFavoritesModel: null

    // The favourites (FavoritesGroupedModel, a view of the store): every
    // change goes through it. Null disables favourites (tests).
    property var favoritesGroupedModel: null

    // No layout; pure controller - an Item only to sit in the panel's tree.
    visible: false

    // --- Mutations ---
    //
    // Single source of truth for favourite add/remove/toggle, so views don't
    // each reimplement the prefixing and the folder-cleanup-on-unfavourite
    // dance. All take a bare storageId; prefixing is internal.

    function isFavorite(sid) {
        return !!favoritesGroupedModel && !!sid
            && favoritesGroupedModel.isFavorite(FavoriteId.toPrefixed(sid))
    }

    // Favourite @p sids not yet favourites, after the arrangement, in order.
    function addFavorites(sids) {
        const ids = sids.filter(s => !!s).map(s => FavoriteId.toPrefixed(s))
        if (favoritesGroupedModel && ids.length > 0)
            favoritesGroupedModel.addFavorites(ids)
    }

    function addFavorite(sid) {
        addFavorites([sid])
    }

    // Unfavourite @p sid here, and forget its place in the arrangement: a
    // favourite added again later starts after the others, like a new one. (An
    // app unfavourited elsewhere - Kickoff - only hides, and keeps its place.)
    function removeFavorite(sid) {
        if (favoritesGroupedModel && sid)
            favoritesGroupedModel.removeFavorite(FavoriteId.toPrefixed(sid))
    }

    // Folder removal without unfavouriting: the "Remove from Folder" action
    // (#18). Unfavouriting no longer comes here - the model's favoriteRemoved
    // takes the app out of its folder (6074f61).
    function removeFromAnyFolder(sid) {
        if (!favoritesGroupedModel || !sid) return
        const fid = favoritesGroupedModel.folderOfMember(sid)
        if (fid && fid.length > 0)
            favoritesGroupedModel.removeFromFolder(fid, sid)
    }

    function toggleFavorite(sid) {
        if (isFavorite(sid)) {
            removeFavorite(sid)
        } else {
            addFavorite(sid)
        }
    }

    // Ctrl+D on @p sids (a selection, or the highlighted app): add them all,
    // or remove them all when every one is a favourite (FavoriteToggle). One
    // rule for every grid (review 2026-12-14 second round, F15-GLM: the By
    // Category view had no Ctrl+D). Returns the ids it changed.
    function toggleAll(sids) {
        const entries = sids.filter(s => !!s).map(s => ({ sid: s, isFavorite: isFavorite(s) }))
        const plan = FavoriteToggle.plan(entries)
        addFavorites(plan.add)
        for (const s of plan.remove)
            removeFavorite(s)
        return plan.add.concat(plan.remove)
    }

}
