/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "favorites/controllerfavorites.h"

ControllerFavorites::ControllerFavorites(std::shared_ptr<FavoritesFeature> feature, const std::function<void()> &changed)
    : m_feature(std::move(feature))
    , m_grouped(m_feature->store())
{
    AppGridFavoritesModel *favorites = m_feature->model();
    connect(favorites, &AppGridFavoritesModel::enabledChanged, this, changed);
    connect(favorites, &QAbstractItemModel::rowsInserted, this, changed);
    connect(favorites, &QAbstractItemModel::rowsRemoved, this, changed);
    connect(favorites, &QAbstractItemModel::rowsMoved, this, changed);
    connect(favorites, &QAbstractItemModel::modelReset, this, changed);
    connect(favorites, &QAbstractItemModel::layoutChanged, this, changed);
}

ControllerFavorites::~ControllerFavorites()
{
    // Before the members go: the feature, if this was its last holder,
    // resets its model on the way out, which must not reach the controller
    // (review of 2026-12-20).
    disconnect(m_feature->model(), nullptr, this, nullptr);
}
