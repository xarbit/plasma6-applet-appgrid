/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include "apps/appidsmodel.h"
#include "favorites/appgridfavoritesmodel.h"
#include "state/launchstatestore.h"
#include "usage/appusage.h"
#include <QtQmlIntegration/qqmlintegration.h>

#include <QPointer>

/**
 * The recently used apps, most recent first, for the recents row: one row
 * per app with its fields, following KActivities (AppUsage, #242) live. A
 * QML type each recents row creates, given the controller's usage and its
 * store (the hidden apps).
 */
class RecentAppsModel : public AppIdsModel
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(AppUsage *usage READ usage WRITE setUsage NOTIFY usageChanged)
    // The hidden apps are left out.
    Q_PROPERTY(LaunchStateStore *launchState READ launchState WRITE setLaunchState NOTIFY launchStateChanged)
    // At most this many rows, most recent first; 0 shows every recent one
    // KActivities lists. What the row shows - the history is not cut.
    Q_PROPERTY(int limit READ limit WRITE setLimit NOTIFY limitChanged)
    // The favourites, and whether the row leaves them out: a favourite is a
    // click away already (#233). Off by default.
    Q_PROPERTY(AppGridFavoritesModel *favorites READ favorites WRITE setFavorites NOTIFY favoritesChanged)
    Q_PROPERTY(bool hideFavorites READ hideFavorites WRITE setHideFavorites NOTIFY hideFavoritesChanged)

public:
    explicit RecentAppsModel(QObject *parent = nullptr);

    [[nodiscard]] AppUsage *usage() const
    {
        return m_usage.data();
    }
    void setUsage(AppUsage *source);

    [[nodiscard]] LaunchStateStore *launchState() const
    {
        return m_state.data();
    }
    void setLaunchState(LaunchStateStore *state);

    [[nodiscard]] int limit() const
    {
        return m_limit;
    }
    void setLimit(int rows);

    [[nodiscard]] AppGridFavoritesModel *favorites() const
    {
        return m_favorites.data();
    }
    void setFavorites(AppGridFavoritesModel *model);

    [[nodiscard]] bool hideFavorites() const
    {
        return m_hideFavorites;
    }
    void setHideFavorites(bool hide);

Q_SIGNALS:
    void usageChanged();
    void launchStateChanged();
    void limitChanged();
    void favoritesChanged();
    void hideFavoritesChanged();

protected:
    void appsChanged() override;

private:
    /** The recents without apps that are not installed or are hidden, nor
     *  favourites where hideFavorites is on. */
    void refresh();

    QPointer<AppUsage> m_usage;
    QPointer<LaunchStateStore> m_state;
    int m_limit = 0;
    QPointer<AppGridFavoritesModel> m_favorites;
    bool m_hideFavorites = false;
};
