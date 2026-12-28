/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include "apps/appfields.h"

#include "menu/menutree.h" // MenuTree::RawFolder

#include <QAbstractListModel>
#include <QDateTime>
#include <QList>
#include <QSet>
#include <QString>
#include <QVector>

#include <functional>

/** Data for a single installed application. */
struct AppEntry {
    QString name;
    QString icon;
    QString desktopFile;
    QStringList categories; ///< keys (MenuScanner::categoryOf), menu order
    QString genericName;
    QString storageId;
    QStringList keywords;
    QString comment;
    QString installSource;
    /// The .desktop file's Categories (freedesktop's), for the search's
    /// related words; categories above are the menu's.
    QStringList desktopCategories;
    /// Untranslated Name, GenericName and Keywords the translated ones lack
    /// (SearchTerms::untranslated): found by like keywords.
    QStringList searchTerms;
    /// The untranslated Name, where the desktop is not English: another
    /// app's name, never lent to it (SearchTerms::addRelated).
    QString untranslatedName;
    /// The words of its specific freedesktop categories ("Email", "Terminal
    /// Emulator"; SearchTerms::kindWords): what kind of app it is, found
    /// like its generic name.
    QStringList kindTerms;
    /// Made for the running desktop: its Categories name it (KDE under
    /// Plasma), as against another desktop's (GTK, GNOME).
    bool native = false;
    /// Words of the apps of the same specific kind (SearchTerms::addRelated):
    /// found by, below every other match.
    QStringList relatedTerms;
    /// Every menu folder the app sits in (its relPath, "" for the menu's root),
    /// in the menu's order: one for an occurrence, all of them once merged
    /// (#201; each category's subfolder for the sections).
    QStringList folders;
    // A favourite the XDG menu doesn't list (#224): served for the favourites
    // view and the search only, never in the grid.
    bool outsideMenu = false;
    // Of those, one that is no app: a file, a web link, a .desktop file
    // outside the menu (#243). Its name and icon are AppResolver's, read
    // live: what DocumentInfo learns off the GUI thread - a file's type, a
    // site's icon, whether KDE trusts a .desktop file.
    bool favoriteItem = false;
    /// Where the menu lists the app in each of its folders, parallel to
    /// folders: its place in the walk, which follows the menu editor's order
    /// (#223). Per folder: an app in two folders sorted by its first place
    /// in both (review 2026-12-15, A1-SO). Empty for an app outside the menu.
    QList<int> menuPositions;
};

/**
 * @brief Flat list model of installed applications.
 *
 * Loads the XDG application menu hierarchy via KServiceGroup and exposes
 * each application with its name, icon, category, and desktop file path.
 */
class AppModel : public QAbstractListModel
{
    Q_OBJECT

public:
    // The app roles, one vocabulary for every model that shows apps
    // (AppFields; review 2026-12-14 second round, R1-A).
    enum Roles {
        NameRole = AppFields::Name,
        IconRole = AppFields::IconName,
        DesktopFileRole = AppFields::DesktopFile,
        CategoriesRole = AppFields::Categories,
        GenericNameRole = AppFields::GenericName,
        StorageIdRole = AppFields::StorageId,
        KeywordsRole = AppFields::Keywords,
        CommentRole = AppFields::Comment,
        InstallSourceRole = AppFields::InstallSource,
        OutsideMenuRole = AppFields::OutsideMenu,
        MenuPositionsRole = AppFields::MenuPositions,
        CategoryNamesRole = AppFields::CategoryNames,
        FoldersRole = AppFields::Folders,
        SearchTermsRole = AppFields::SearchTerms,
        RelatedTermsRole = AppFields::RelatedTerms,
        KindTermsRole = AppFields::KindTerms,
        NativeRole = AppFields::Native,
    };

    explicit AppModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    /** The categories by key, in the menu's order. A key is a category's
     *  identity, the same in every language: its top-level menu folder
     *  ("Games"), "Other" for the menu-root apps. What a setting stores and
     *  what the views select (review 2026-12-13, Z1-DS: the translated name
     *  lapsed with the language). */
    [[nodiscard]] Q_INVOKABLE QStringList categories() const;
    /** The shown name of category @p key (its menu folder's caption); the
     *  key itself for an unknown one. */
    [[nodiscard]] Q_INVOKABLE QString categoryName(const QString &key) const;
    /** The menu folder of category @p key, for the menu editor; empty for the
     *  menu-root apps' "Other". */
    [[nodiscard]] Q_INVOKABLE QString categoryMenuPath(const QString &key) const;
    [[nodiscard]] Q_INVOKABLE QString categoryIcon(const QString &key) const;
    /** Category @p key holds the menu-root apps beside its menu folder's own:
     *  rooted at the folder, they show too (review 2026-12-15, A2-SO). */
    [[nodiscard]] Q_INVOKABLE bool categoryHoldsRootApps(const QString &key) const;
    /** The tab the menu-root apps are under: the category they joined
     *  (categoryHoldsRootApps), else "Other" (review 2026-12-20, K15). */
    [[nodiscard]] Q_INVOKABLE QString rootAppsKey() const;

    /** Storage ids of every app the menu lists, in model order. The new-app
     *  tracker diffs this against its stored baseline. */
    [[nodiscard]] QStringList storageIds() const;

    /** The cached menu scan behind this model — every subgroup and every app
     *  *occurrence* (pre-dedup, each in its one folder). The folder tree
     *  (#201) is built from this, so the menu is walked once for both views.
     *  Refreshed on each reload(); read after the model's first load. */
    [[nodiscard]] const QList<MenuTree::RawFolder> &menuFolders() const
    {
        return m_menuFolders;
    }
    [[nodiscard]] const QVector<AppEntry> &occurrences() const
    {
        return m_occurrences;
    }

    /** What a category is besides its key: its shown name, its icon (empty
     *  where a menu folder carries none: categoryIcon() falls back) and its
     *  menu folder. */
    struct CategoryInfo {
        QString name;
        QString icon;
        QString menuPath;
    };
    /** Every category by its key: the top-level folders of @p folders and the
     *  menu-root apps' "Other". Built in one place (review 2026-12-14 second
     *  round, R3-A: three tables, three loops). */
    [[nodiscard]] static QHash<QString, CategoryInfo> categoryInfo(const QList<MenuTree::RawFolder> &folders);
    /** The category the menu-root apps carry: "Other", or the top-level
     *  folder's they joined (MenuScanner::shareRootCategory); empty with no
     *  root apps. */
    [[nodiscard]] static QString rootAppsCategory(const QVector<AppEntry> &apps);
    /** @p categories (the apps' own, in the menu's order) with the
     *  top-level folders of @p folders no app is in yet that the user made
     *  (@p isOwn of their .directory file) - a category just made - each
     *  after the folder before it (review 2026-12-20, U6: else it had no
     *  tab at all, whatever "Hide empty categories" said). A system
     *  folder with no app stays out, as Kickoff leaves it out. */
    [[nodiscard]] static QStringList
    withEmptyCategories(QStringList categories, const QList<MenuTree::RawFolder> &folders, const std::function<bool(const QString &)> &isOwn);

    /** The favourite storage ids. A favourite the menu doesn't list (an app
     *  with no categories under a menu file without a catch-all, or one the
     *  user removed with the menu editor) is still served, flagged
     *  OutsideMenuRole, so the favourites can show and launch it the way
     *  Kickoff's do (#224). */
    void setFavoriteApps(const QStringList &favorites);

    /** Read again when the KSycoca database file is another than the one
     *  last read: for MenuStore::rebuilt, as KSycoca's databaseChanged
     *  may never come. */
    void reloadIfStale();

private Q_SLOTS:
    void reload();

private:
    void loadApplications();
    [[nodiscard]] QStringList favoritesOutsideMenu() const;
    /** The rows of the favourites the menu leaves out, @p ids. */
    [[nodiscard]] static QList<AppEntry> outsideMenuEntries(const QStringList &ids);
    /** Puts @p ids' rows in place of the last ones, row by row. */
    void replaceOutsideMenu(const QStringList &ids);

    QVector<AppEntry> m_apps;
    QStringList m_categories;
    // Each category's name, icon and menu folder by key, built with each load
    // (review 2026-12-14 second round, A7-MI; one table, R3-A).
    QHash<QString, CategoryInfo> m_categoryInfo;
    QString m_rootAppsCategory;
    // Cached menu scan (see menuFolders()/occurrences()): the folder tree reads
    // these so the KServiceGroup walk runs once, not once per view.
    QList<MenuTree::RawFolder> m_menuFolders;
    QVector<AppEntry> m_occurrences;
    // Set once the first load ran; setFavoriteApps() only reloads after that.
    bool m_loaded = false;
    // The database file's time when it was read last (reloadIfStale).
    QDateTime m_readDatabase;
    QStringList m_favoriteApps;
    // Storage ids the menu lists, and the favourites it leaves out.
    QSet<QString> m_placed;
    QStringList m_outsideMenu;
};
