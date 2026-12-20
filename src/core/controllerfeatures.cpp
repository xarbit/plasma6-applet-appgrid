/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "core/controllerfeatures.h"

#include "appgridconfig.h"
#include "apps/appfiltermodel.h"
#include "core/appgridcore.h"
#include "favorites/controllerfavorites.h"
#include "system/launchservice.h"

ControllerFeatures::ControllerFeatures(AppGridCore &core, AppFilterModel &filter, LaunchService &launch)
    : m_core(core)
    , m_filter(filter)
    , m_launch(launch)
{
    // No settings, no history: nothing told to KActivities (apply()).
    m_launch.setReportsUse(false);
}

ControllerFeatures::~ControllerFeatures()
{
    // In a set order, while the view's models are alive (review
    // 2026-12-20, S2). Let go, not switched off: the badge forgets
    // nothing.
    dropNewApps();
    m_usageHistory.reset();
    m_favorites.reset();
}

void ControllerFeatures::apply(const AppGridConfig &config)
{
    setFavoritesEnabled(config.enableFavorites());
    setUsageHistoryEnabled(config.enableUsageHistory());
    setNewAppBadgeEnabled(config.showNewAppBadge());
    // Nor is AppGrid's own use told to KActivities without the history.
    m_launch.setReportsUse(config.enableUsageHistory());
}

void ControllerFeatures::release()
{
    setFavoritesEnabled(false);
    setUsageHistoryEnabled(false);
    dropNewApps();
    m_launch.setReportsUse(false);
}

AppGridFavoritesModel *ControllerFeatures::favoritesModel() const
{
    return m_favorites ? m_favorites->model() : nullptr;
}

FavoritesGroupedModel *ControllerFeatures::favoritesGroupedModel() const
{
    return m_favorites ? m_favorites->grouped() : nullptr;
}

AppUsage *ControllerFeatures::appUsage() const
{
    return m_usageHistory.get();
}

void ControllerFeatures::setFavoritesEnabled(bool enabled)
{
    if (enabled == (m_favorites != nullptr)) {
        return;
    }
    // Let go after QML has (favoritesChanged): its views drop the models
    // before they are gone.
    std::unique_ptr<ControllerFavorites> gone;
    if (enabled) {
        // The favourites as KActivities lists them rank search results and
        // make the favourites tab's search.
        m_favorites = std::make_unique<ControllerFavorites>(m_core.favorites(), [this]() {
            syncFavorites();
        });
    } else {
        gone = std::move(m_favorites);
    }
    syncFavorites();
    Q_EMIT favoritesChanged();
}

void ControllerFeatures::setUsageHistoryEnabled(bool enabled)
{
    if (enabled == (m_usageHistory != nullptr)) {
        return;
    }
    // Let go after QML has (appUsageChanged), as the favourites.
    std::shared_ptr<AppUsageProvider> gone;
    if (enabled) {
        m_usageHistory = m_core.usageHistory();
        connect(m_usageHistory.get(), &AppUsage::scoresChanged, this, &ControllerFeatures::syncScores);
    } else {
        disconnect(m_usageHistory.get(), nullptr, this, nullptr);
        gone = std::move(m_usageHistory);
    }
    // Another view may hold the history: its scores are not this view's.
    syncScores();
    Q_EMIT appUsageChanged();
}

void ControllerFeatures::setNewAppBadgeEnabled(bool enabled)
{
    if (enabled == (m_newApps != nullptr)) {
        return;
    }
    if (enabled) {
        m_newApps = m_core.newApps();
        connect(m_newApps.get(), &NewAppsTracker::newAppsChanged, this, [this]() {
            m_filter.setNewApps(m_newApps->newApps());
        });
        // Opened from here: no longer new, KActivities told or not (review
        // 2026-12-20, S1).
        connect(&m_launch, &LaunchService::appLaunched, m_newApps.get(), &NewAppsTracker::markOpened);
        m_filter.setNewApps(m_newApps->newApps());
        return;
    }
    // The last view with the badge switched it off: what it saw is
    // forgotten, so on again it starts fresh (owner, 2026-12-20). Not on
    // teardown: quitting is no switch.
    if (m_newApps.use_count() == 1) {
        m_newApps->forget();
    }
    dropNewApps();
}

void ControllerFeatures::dropNewApps()
{
    if (!m_newApps) {
        return;
    }
    disconnect(m_newApps.get(), nullptr, this, nullptr);
    disconnect(&m_launch, nullptr, m_newApps.get(), nullptr);
    m_newApps.reset();
    m_filter.setNewApps({});
}

void ControllerFeatures::syncFavorites()
{
    // None without them: no favourite ranks higher, and no favourite file,
    // link or app outside the menu is in the search (AppFilterModel,
    // AppModel).
    m_filter.setFavoriteApps(m_favorites ? m_favorites->model()->favoriteIds() : QStringList());
}

void ControllerFeatures::syncScores()
{
    m_filter.setFrecencyScores(m_usageHistory ? m_usageHistory->scores() : QHash<QString, int>());
}
