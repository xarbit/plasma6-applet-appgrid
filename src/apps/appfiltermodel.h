/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include <QHash>
#include <QPointer>
#include <QSet>
#include <QStringList>
#include <QVariantMap>
#include <QtQmlIntegration/qqmlintegration.h>

#include <memory>

#include "apps/appranking.h"
#include "apps/approwindex.h"
#include "apps/appsearch.h"
#include "apps/filterproxymodel.h"

/**
 * @brief Proxy model adding search, category filtering, and app hiding.
 *
 * Wraps AppModel and provides QML-bindable properties for live filtering.
 * Also hides/unhides by storageId and returns row data as a QVariantMap.
 */
class HiddenApps;
class LaunchStateStore;

class AppFilterModel : public FilterProxyModel
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Owned by the launcher controller")
    // Only what QML reads or writes is a property; the launch state, the
    // favourites, the defaults and the count are the controller's to set
    // (review 2026-12-13, B6-DS).
    Q_PROPERTY(QString filterCategory READ filterCategory WRITE setFilterCategory NOTIFY filterCategoryChanged)
    Q_PROPERTY(QString searchText READ searchText WRITE setSearchText NOTIFY searchTextChanged)
    Q_PROPERTY(int sortMode READ sortMode WRITE setSortMode NOTIFY sortModeChanged)
    Q_PROPERTY(bool sortFavoritesAlphabetically READ sortFavoritesAlphabetically WRITE setSortFavoritesAlphabetically NOTIFY sortFavoritesAlphabeticallyChanged)
    // Opt-in: surface hidden apps in search results so a deliberately
    // hidden tool can still be found by name. Default false — hidden
    // means hidden, including from search; on → search bypasses the
    // hidden-set so a typed name still finds the app without un-hiding
    // it from the grid.
    Q_PROPERTY(bool searchShowsHidden READ searchShowsHidden WRITE setSearchShowsHidden NOTIFY searchShowsHiddenChanged)
    // Bumped on a system icon-theme change so QML icons can force a reload
    // (a same-named icon won't re-resolve on its own).
    Q_PROPERTY(int iconGeneration READ iconGeneration NOTIFY iconGenerationChanged)

public:
    /** Sort modes for the grid view. */
    enum SortMode {
        Alphabetical = AppRanking::Alphabetical,
        MostUsed = AppRanking::MostUsed,
    };
    Q_ENUM(SortMode)

    explicit AppFilterModel(QObject *parent = nullptr);
    ~AppFilterModel() override;

    /** Read and change the hidden apps in @p state (not owned). Until one is
     *  set the model keeps them in a store of its own, in memory. */
    void setLaunchState(LaunchStateStore *state);

    [[nodiscard]] QString filterCategory() const;
    void setFilterCategory(const QString &category);

    [[nodiscard]] QString searchText() const;
    void setSearchText(const QString &text);

    /** Set the search text, category filter and favourites-only mode together
     *  in a single proxy pass. A search starting or ending changes all three;
     *  setting them one by one re-filtered up to three times and sent the view
     *  one notification per removed row range. */
    Q_INVOKABLE void setSearchState(const QString &text, const QString &category, bool favoritesOnly);

    [[nodiscard]] int count() const;
    [[nodiscard]] int iconGeneration() const
    {
        return m_iconGeneration;
    }

    [[nodiscard]] QStringList hiddenApps() const;
    void setHiddenApps(const QStringList &list);

    [[nodiscard]] QStringList favoriteApps() const;
    void setFavoriteApps(const QStringList &list);

    [[nodiscard]] int sortMode() const;
    void setSortMode(int mode);

    /** Storage ids currently shown with the "new" badge, computed by
     *  NewAppsTracker (recently installed and unused). */
    void setNewApps(const QSet<QString> &newApps);

    // The tests' way in: the launcher sets the favourites filter with the
    // search, in one step (setSearchState). Kept on purpose (B2-DS).
    [[nodiscard]] bool showFavoritesOnly() const;
    void setShowFavoritesOnly(bool enabled);

    void setDefaultApps(const QStringList &list);
    /** Storage ids of the role defaults (default browser / mail / file
     *  manager / terminal); they outrank the mime defaults in search. */
    void setPreferredApps(const QSet<QString> &apps);

    // How much each app was used lately, from KActivities (#242): the Most
    // Used sort, and - with searchUsesFrecency (on by default) - the
    // tie-break between equal search matches.
    void setFrecencyScores(const QHash<QString, int> &scores);
    [[nodiscard]] const QHash<QString, int> &frecencyScores() const
    {
        return m_ranking.frecencyScores();
    }
    void setSearchUsesFrecency(bool enabled);

    [[nodiscard]] bool searchShowsHidden() const;
    void setSearchShowsHidden(bool enabled);

    // Cheap membership test for the hidden set — used by RunnerFilterModel
    // so it can apply the same searchShowsHidden gate to KRunner rows,
    // and by QML's context menu to toggle the Hide / Unhide label.
    [[nodiscard]] Q_INVOKABLE bool isHidden(const QString &storageId) const;

    // Categories by key, as AppModel serves them.
    [[nodiscard]] Q_INVOKABLE QStringList categories() const;
    [[nodiscard]] Q_INVOKABLE QString categoryName(const QString &key) const;
    [[nodiscard]] Q_INVOKABLE QString categoryMenuPath(const QString &key) const;
    [[nodiscard]] Q_INVOKABLE bool categoryHoldsRootApps(const QString &key) const;
    [[nodiscard]] Q_INVOKABLE QString rootAppsKey() const;
    [[nodiscard]] Q_INVOKABLE QString categoryIcon(const QString &key) const;
    [[nodiscard]] Q_INVOKABLE QVariantMap get(int proxyRow) const;
    // Hide by storageId — needed for bulk hide where the proxy index of
    // earlier sids in the batch would shift as each hide invalidates the
    // filter. Idempotent: re-hiding an already-hidden sid is a no-op.
    Q_INVOKABLE void hideByStorageId(const QString &storageId);
    Q_INVOKABLE void unhideApp(const QString &storageId);
    [[nodiscard]] Q_INVOKABLE bool isFavorite(const QString &storageId) const;

    [[nodiscard]] bool sortFavoritesAlphabetically() const;
    void setSortFavoritesAlphabetically(bool enabled);
    [[nodiscard]] Q_INVOKABLE QVariantMap getByStorageId(const QString &storageId) const;
    [[nodiscard]] Q_INVOKABLE bool isNewApp(const QString &storageId) const;
    [[nodiscard]] Q_INVOKABLE QStringList nonEmptyCategories() const;

    // Inline-completion word for the search field: scans the ranked, filtered
    // rows for the best name, term or word that starts with @p query
    // (AppSearch::completion), so typing completes to a matching term even when the top
    // result's name itself doesn't start with the input. Empty if none.
    [[nodiscard]] Q_INVOKABLE QString completionFor(const QString &query) const;

Q_SIGNALS:
    void iconGenerationChanged();
    void filterCategoryChanged();
    void searchTextChanged();
    void hiddenAppsChanged();
    void favoriteAppsChanged();
    void sortModeChanged();
    void newAppsChanged();
    void searchShowsHiddenChanged();
    void showFavoritesOnlyChanged();
    void sortFavoritesAlphabeticallyChanged();
    void categoriesChanged();

protected:
    bool filterAcceptsRow(int sourceRow, const QModelIndex &sourceParent) const override;
    bool lessThan(const QModelIndex &left, const QModelIndex &right) const override;

private:
    // Emit categoriesChanged when a source reload changed the category list:
    // the category bar rebuilds its tabs only on that signal.
    void announceCategoriesIfChanged();
    // The categories the bar was last told about, each as key, name, icon.
    QStringList m_announcedCategories;

    // Store @p text and its folded forms, and drop the cached relevance.
    void applySearchText(const QString &text);

    QString m_filterCategory;
    AppSearch::Query m_query;
    int m_sortMode = Alphabetical;
    int m_iconGeneration = 0;
    QSet<QString> m_newApps; // storage ids with the new-app badge (from NewAppsTracker)
    bool m_searchShowsHidden = false;
    bool m_showFavoritesOnly = false;
    bool m_sortFavoritesAlphabetically = false;

    // The hidden apps live in the launch state store; the filter reads its
    // lookup through hidden().
    [[nodiscard]] const HiddenApps &hidden() const;
    std::unique_ptr<LaunchStateStore> m_ownState;
    QPointer<LaunchStateStore> m_state;
    // The sort order: favourites, default apps, frecency and the cached
    // per-row sort inputs.
    AppRanking m_ranking;

    // The source rows by storage id, and their search haystacks.
    AppRowIndex m_index;
};
