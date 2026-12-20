/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include <QObject>

#include <memory>

class AppFilterModel;
class AppGridConfig;
class AppGridCore;
class AppGridFavoritesModel;
class AppUsage;
class AppUsageProvider;
class ControllerFavorites;
class FavoritesGroupedModel;
class LaunchService;
class NewAppsTracker;

/**
 * @brief One view's share of the switched features (General -
 * Enable/Disable Core Features): the favourites, the usage history and
 * the new-app badge, held while the settings have them on, and what the
 * view's models get of them.
 *
 * The process makes each feature for the first view that holds it and
 * drops it with the last (AppGridCore::favorites(), usageHistory(),
 * newApps()); every front end reads the same settings, and each view
 * follows a change on its own, one after the other. This is that view's
 * side: it takes or lets go of each as apply() says, feeds the filter
 * model (favourite ids, scores, new apps), stops the launch service
 * telling KActivities without the history, and lets the badge clear an
 * app the view opens.
 */
class ControllerFeatures : public QObject
{
    Q_OBJECT

public:
    /** For a view over @p filter and @p launch, all three of which must
     *  outlive this; @p core makes the features. Nothing held yet: no
     *  settings, no features. */
    ControllerFeatures(AppGridCore &core, AppFilterModel &filter, LaunchService &launch);
    ~ControllerFeatures() override;

    /** Take or let go of each feature as @p config has it. */
    void apply(const AppGridConfig &config);
    /** No settings: let go of all - let go, not switched off: the
     *  badge forgets nothing. */
    void release();

    /** Null while the favourites are off. */
    [[nodiscard]] AppGridFavoritesModel *favoritesModel() const;
    [[nodiscard]] FavoritesGroupedModel *favoritesGroupedModel() const;
    /** Null while the usage history is off. */
    [[nodiscard]] AppUsage *appUsage() const;

Q_SIGNALS:
    /** The favourites came or went. */
    void favoritesChanged();
    /** The usage history came or went. */
    void appUsageChanged();

private:
    void setFavoritesEnabled(bool enabled);
    void setUsageHistoryEnabled(bool enabled);
    void setNewAppBadgeEnabled(bool enabled);
    // Let go of the badge's tracker, not switched off: nothing forgotten.
    void dropNewApps();
    // Their ids into the search's ranking: none without them.
    void syncFavorites();
    // The scores into the filter model: none without the history.
    void syncScores();

    AppGridCore &m_core;
    AppFilterModel &m_filter;
    LaunchService &m_launch;
    std::unique_ptr<ControllerFavorites> m_favorites;
    std::shared_ptr<AppUsageProvider> m_usageHistory;
    std::shared_ptr<NewAppsTracker> m_newApps;
};
