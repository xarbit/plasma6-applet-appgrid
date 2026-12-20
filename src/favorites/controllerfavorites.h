/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include "favorites/favoritesfeature.h"
#include "favorites/favoritesgroupedmodel.h"

#include <QObject>

#include <functional>
#include <memory>

/**
 * @brief One view's favourites, while it has them switched on: the
 * process's FavoritesFeature and the view's own favourites tab over it
 * (the open folder, a drag).
 *
 * AppGridController holds one while the settings say on, and none
 * otherwise (General - Features). It tells the controller when the
 * favourites change, and stops telling it before any of it goes: the
 * feature, the last holder letting go, resets its model while it is torn
 * down, and the controller may be half gone by then.
 */
class ControllerFavorites : public QObject
{
    Q_OBJECT
public:
    /** Over @p feature; @p changed runs on every change of its list. */
    ControllerFavorites(std::shared_ptr<FavoritesFeature> feature, const std::function<void()> &changed);
    ~ControllerFavorites() override;

    [[nodiscard]] AppGridFavoritesModel *model() const
    {
        return m_feature->model();
    }
    [[nodiscard]] FavoritesGroupedModel *grouped()
    {
        return &m_grouped;
    }

private:
    std::shared_ptr<FavoritesFeature> m_feature;
    // Over m_feature's store: declared after it, so it goes first.
    FavoritesGroupedModel m_grouped;
};
