/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Favourite add/remove/toggle for the views, over the controller's
    KActivities favourites model. The controller keeps the filter model and
    the folder layout in step with that model; this file only routes the
    user's actions.
*/

import QtQuick

import "../js/favoriteid.js" as FavoriteId
import "../js/favoritetoggle.js" as FavoriteToggle

Item {
    id: manager

    // --- Inputs ---

    // AppGridFavoritesModel from the controller; null disables favourites
    // (e.g. tests without the C++ plugin).
    property var sharedFavoritesModel: null

    // The C++ grouped model (issue #18), for pulling an unfavourited app out
    // of its folder; left null disables folders (e.g. tests).
    property var favoritesGroupedModel: null

    // No layout; pure controller - an Item only to sit in the panel's tree.
    visible: false

    // --- Mutations ---
    //
    // Single source of truth for favourite add/remove/toggle, so views don't
    // each reimplement the prefixing and the folder-cleanup-on-unfavourite
    // dance. All take a bare storageId; prefixing is internal.

    function isFavorite(sid) {
        return !!sharedFavoritesModel && !!sid
            && sharedFavoritesModel.isFavorite(FavoriteId.toPrefixed(sid))
    }

    function addFavorite(sid) {
        if (sharedFavoritesModel && sid)
            sharedFavoritesModel.addFavorite(FavoriteId.toPrefixed(sid))
    }

    // Unfavourite @p sid here, and forget its place in the arrangement: a
    // favourite added again later starts after the others, like a new one. (An
    // app unfavourited elsewhere - Kickoff - only hides, and keeps its place.)
    function removeFavorite(sid) {
        if (!sharedFavoritesModel || !sid) return
        // The model's favoriteRemoved takes it out of the folder layout
        // (the controller wires it), for every caller alike.
        sharedFavoritesModel.removeFavorite(FavoriteId.toPrefixed(sid))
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
        for (const s of plan.add)
            addFavorite(s)
        for (const s of plan.remove)
            removeFavorite(s)
        return plan.add.concat(plan.remove)
    }

    // Favourite @p sid only if it isn't already — adding any app to a folder
    // auto-favourites it in one step (#18).
    function ensureFavorite(sid) {
        if (!isFavorite(sid))
            addFavorite(sid)
    }
}
