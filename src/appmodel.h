/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include "appfields.h"

#include "menutree.h" // MenuTree::RawFolder

#include <QAbstractListModel>
#include <QList>
#include <QSet>
#include <QString>
#include <QVector>

/** Data for a single installed application. */
struct AppEntry {
    QString name;
    QString icon;
    QString desktopFile;
    QStringList categories;
    QString genericName;
    QString storageId;
    QStringList keywords;
    QString comment;
    QString installSource;
    QString folderRelPath; ///< menu path of the group this occurrence sits in (#201)
    // A favourite the XDG menu doesn't list (#224): served for the favourites
    // view only, never in the grid.
    bool outsideMenu = false;
    // Where the menu lists the app, in system mode (#223): its first place in
    // the walk, which follows the menu editor's order. -1 elsewhere.
    int menuPosition = -1;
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
    Q_PROPERTY(bool useSystemCategories READ useSystemCategories WRITE setUseSystemCategories NOTIFY useSystemCategoriesChanged)

public:
    // The app roles, one vocabulary for every model that shows apps
    // (AppFields; review 2026-12-14 second round, R1-A).
    enum Roles {
        NameRole = AppFields::Name,
        IconRole = AppFields::IconName,
        DesktopFileRole = AppFields::DesktopFile,
        CategoryRole = AppFields::Category,
        CategoriesRole = AppFields::Categories,
        GenericNameRole = AppFields::GenericName,
        StorageIdRole = AppFields::StorageId,
        KeywordsRole = AppFields::Keywords,
        CommentRole = AppFields::Comment,
        InstallSourceRole = AppFields::InstallSource,
        OutsideMenuRole = AppFields::OutsideMenu,
        MenuPositionRole = AppFields::MenuPosition,
    };

    explicit AppModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    [[nodiscard]] Q_INVOKABLE QStringList categories() const;
    [[nodiscard]] Q_INVOKABLE QString categoryMenuPath(const QString &category) const;
    [[nodiscard]] Q_INVOKABLE QString categoryIcon(const QString &category) const;
    /** A category's identity, the same in every language: the bucket token
     *  ("Games") in AppGrid's own categories, the top-level menu folder in
     *  KDE's menu. What a setting stores (review 2026-12-13, Z1-DS: the
     *  translated name lapsed with the language). Empty for an unknown one. */
    [[nodiscard]] Q_INVOKABLE QString categoryKey(const QString &category) const;
    /** The category named now for @p key, empty when the current mode has
     *  none. */
    [[nodiscard]] Q_INVOKABLE QString categoryForKey(const QString &key) const;

    /** Storage ids of every app the menu lists, in model order. The new-app
     *  tracker diffs this against its stored baseline. */
    [[nodiscard]] QStringList storageIds() const;

    /** The cached menu scan behind this model — every subgroup and every app
     *  *occurrence* (pre-dedup, each with its folderRelPath). The folder tree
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

    // Pure helpers — testable without constructing the model.
    [[nodiscard]] static QStringList mapCategories(const QStringList &categories);

    /** Each category's icon: in system mode a top-level menu folder's
     *  .directory icon from @p folders (keyed by its caption), else the
     *  built-in buckets' (keyed by their translated label). Empty where a
     *  folder carries none: categoryIcon() falls back. */
    [[nodiscard]] static QHash<QString, QString> categoryIcons(bool systemMode, const QList<MenuTree::RawFolder> &folders);
    /** Category name -> key (see categoryKey()), for either mode. */
    [[nodiscard]] static QHash<QString, QString> categoryKeys(bool systemMode, const QList<MenuTree::RawFolder> &folders);

    [[nodiscard]] bool useSystemCategories() const;
    void setUseSystemCategories(bool enabled);

    /** The favourite storage ids. A favourite the menu doesn't list (an app
     *  with no categories under a menu file without a catch-all, or one the
     *  user removed with the menu editor) is still served, flagged
     *  OutsideMenuRole, so the favourites can show and launch it the way
     *  Kickoff's do (#224). */
    void setFavoriteApps(const QStringList &favorites);

Q_SIGNALS:
    void useSystemCategoriesChanged();

private Q_SLOTS:
    void reload();

private:
    void loadApplications();
    [[nodiscard]] QStringList favoritesOutsideMenu() const;

    QVector<AppEntry> m_apps;
    QStringList m_categories;
    QHash<QString, QString> m_categoryMenuPaths;
    QHash<QString, QString> m_categoryIcons;
    // Category name -> key, built with each load: categoryForKey() runs on
    // every launcher open and rebuilt it per call (review 2026-12-14 second
    // round, A7-MI).
    QHash<QString, QString> m_categoryKeys;
    // Cached menu scan (see menuFolders()/occurrences()): the folder tree reads
    // these so the KServiceGroup walk runs once, not once per view.
    QList<MenuTree::RawFolder> m_menuFolders;
    QVector<AppEntry> m_occurrences;
    bool m_useSystemCategories = false;
    // Set once the first load ran; setFavoriteApps() only reloads after that.
    bool m_loaded = false;
    QStringList m_favoriteApps;
    // Storage ids the menu lists, and the favourites it leaves out.
    QSet<QString> m_placed;
    QStringList m_outsideMenu;
};
