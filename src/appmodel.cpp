/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "appmodel.h"

#include "favoriteid.h"

#include "appmodelassembly.h"
#include "menuscanner.h"

#include <KLocalizedString>
#include <KService>
#include <KSycoca>

#include <QTimer>

#include <algorithm>

AppModel::AppModel(QObject *parent)
    : QAbstractListModel(parent)
{
    // Defer the .desktop scan out of the constructor so it does not block
    // plasmashell startup. The model is empty only until the first event
    // loop pass — long before the launcher window can be opened.
    QTimer::singleShot(0, this, &AppModel::reload);
    connect(KSycoca::self(), &KSycoca::databaseChanged, this, &AppModel::reload);
    // Icon-theme / icon-file refresh (#86, #103) is handled by
    // AppFilterModel::iconGeneration, which the delegates watch to force an
    // in-place reload — see there.
}

int AppModel::rowCount(const QModelIndex &parent) const
{
    if (parent.isValid()) {
        return 0;
    }
    return m_apps.size();
}

QVariant AppModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_apps.size()) {
        return {};
    }

    const auto &app = m_apps[index.row()];
    switch (role) {
    case NameRole:
        return app.name;
    case IconRole:
        return app.icon;
    case DesktopFileRole:
        return app.desktopFile;
    case CategoriesRole:
        return app.categories;
    case FoldersRole:
        return app.folders;
    case CategoryNamesRole: {
        QStringList names;
        names.reserve(app.categories.size());
        for (const QString &key : app.categories) {
            names.append(categoryName(key));
        }
        return names;
    }
    case GenericNameRole:
        return app.genericName;
    case StorageIdRole:
        return app.storageId;
    case KeywordsRole:
        return app.keywords;
    case CommentRole:
        return app.comment;
    case InstallSourceRole:
        return app.installSource;
    case OutsideMenuRole:
        return app.outsideMenu;
    case MenuPositionsRole:
        return QVariant::fromValue(app.menuPositions);
    default:
        return {};
    }
}

QHash<int, QByteArray> AppModel::roleNames() const
{
    return AppFields::roleNames();
}

void AppModel::loadApplications()
{
    // One menu walk feeds both the flat list and the folder tree — see
    // MenuScanner. It returns an AppEntry per service occurrence (dedup/merge/
    // sort is pure, AppModelAssembly::assemble) plus every subgroup as a
    // RawFolder (the tree reads m_menuFolders, never re-walks). The top-level
    // groups are the categories, as kmenuedit arranges them.
    MenuScanner::RawScan scan = MenuScanner::scan();
    m_menuFolders = std::move(scan.folders);
    m_occurrences = std::move(scan.occurrences);
    m_categoryInfo = categoryInfo(m_menuFolders);

    auto assembled = AppModelAssembly::assemble(m_occurrences);
    m_apps = std::move(assembled.apps);
    m_categories = std::move(assembled.categories);
    for (const AppEntry &app : std::as_const(m_apps)) {
        m_placed.insert(app.storageId);
    }
    m_rootAppsCategory = rootAppsCategory(m_apps);

    // Favourites the menu leaves out: listed after the menu's apps, and kept
    // out of m_categories and the occurrences, so no category or folder shows
    // for an app the grid hides.
    m_outsideMenu = favoritesOutsideMenu();
    m_apps.append(outsideMenuEntries(m_outsideMenu));
    m_loaded = true;
}

QList<AppEntry> AppModel::outsideMenuEntries(const QStringList &ids)
{
    QList<AppEntry> entries;
    for (const QString &storageId : ids) {
        if (auto appEntry = MenuScanner::entryFor(KService::serviceByStorageId(storageId), QString())) {
            appEntry->outsideMenu = true;
            entries.append(*appEntry);
        }
    }
    return entries;
}

void AppModel::replaceOutsideMenu(const QStringList &ids)
{
    // Their rows are the last ones: removed and inserted, the menu's apps
    // untouched - not a reset and a new walk of the menu for one favourite
    // (review 2026-12-15, A3-SO (b)).
    const auto first = std::find_if(m_apps.cbegin(), m_apps.cend(), [](const AppEntry &app) {
        return app.outsideMenu;
    });
    const int from = int(std::distance(m_apps.cbegin(), first));
    if (from < m_apps.size()) {
        beginRemoveRows({}, from, int(m_apps.size()) - 1);
        m_apps.resize(from);
        endRemoveRows();
    }
    m_outsideMenu = ids;
    const QList<AppEntry> entries = outsideMenuEntries(ids);
    if (!entries.isEmpty()) {
        beginInsertRows({}, int(m_apps.size()), int(m_apps.size() + entries.size()) - 1);
        m_apps.append(entries);
        endInsertRows();
    }
}

QHash<QString, AppModel::CategoryInfo> AppModel::categoryInfo(const QList<MenuTree::RawFolder> &folders)
{
    QHash<QString, CategoryInfo> info;
    // A category is a top-level group: its folder ("Education", not
    // "Education/Science") the key and the menu path, its caption the name,
    // its .directory icon the icon.
    for (const auto &folder : folders) {
        const QString key = MenuScanner::categoryOf(folder.relPath);
        if (folder.relPath == key + QLatin1Char('/')) {
            info.insert(key, {folder.name, folder.icon, key});
        }
    }
    // The menu-root apps' category (MenuScanner), unless a folder has the key.
    const QString other = MenuScanner::rootCategoryKey();
    if (!info.contains(other)) {
        info.insert(other, {MenuScanner::rootCategoryLabel(), QString(), QString()});
    }
    return info;
}

QStringList AppModel::categories() const
{
    return m_categories;
}

void AppModel::reload()
{
    // reload() is for app-list changes (KSycoca databaseChanged). Icon-theme /
    // icon-file refresh lives in AppFilterModel::iconGeneration.
    beginResetModel();
    m_apps.clear();
    m_categories.clear();
    m_categoryInfo.clear();
    m_placed.clear();
    loadApplications();
    endResetModel();
}

QStringList AppModel::storageIds() const
{
    QStringList ids;
    ids.reserve(m_apps.size());
    for (const AppEntry &app : m_apps) {
        if (!app.outsideMenu) {
            ids.append(app.storageId);
        }
    }
    return ids;
}

void AppModel::setFavoriteApps(const QStringList &favorites)
{
    if (m_favoriteApps == favorites) {
        return;
    }
    m_favoriteApps = favorites;
    // Nearly every favourite is a menu app already listed; reload only when
    // the favourites the menu leaves out change. Before the first load there
    // is nothing to update: that load reads the list.
    // As sets: a reorder of the favourites (a drag in the Favorites tab)
    // changes no row here, and reloaded the whole menu (review 2026-12-14,
    // A3-GLM).
    if (m_loaded) {
        const QStringList outside = favoritesOutsideMenu();
        if (QSet<QString>(outside.cbegin(), outside.cend()) != QSet<QString>(m_outsideMenu.cbegin(), m_outsideMenu.cend())) {
            replaceOutsideMenu(outside);
        }
    }
}

QStringList AppModel::favoritesOutsideMenu() const
{
    QStringList ids;
    for (const QString &storageId : m_favoriteApps) {
        // A file favourite is no app; KService would read the file itself as a
        // desktop entry (a PDF, parsed line by line, on every favourites change).
        if (FavoriteId::isDocument(storageId)) {
            continue;
        }
        // By the app it names, not the stored string: KService takes an app
        // by its menu id or its desktop name, and a favourite stored by
        // another name was a second row of a listed app (review 2026-12-15,
        // A6-SO).
        const KService::Ptr service = KService::serviceByStorageId(storageId);
        if (!service) {
            continue;
        }
        const QString id = service->storageId();
        if (!m_placed.contains(id) && !ids.contains(id)) {
            ids.append(id);
        }
    }
    return ids;
}

QString AppModel::categoryName(const QString &key) const
{
    const auto it = m_categoryInfo.constFind(key);
    return it != m_categoryInfo.cend() ? it->name : key;
}

QString AppModel::categoryMenuPath(const QString &key) const
{
    return m_categoryInfo.value(key).menuPath;
}

bool AppModel::categoryHoldsRootApps(const QString &key) const
{
    return !key.isEmpty() && key == m_rootAppsCategory && !categoryMenuPath(key).isEmpty();
}

QString AppModel::rootAppsCategory(const QVector<AppEntry> &apps)
{
    for (const AppEntry &app : apps) {
        if (app.folders.contains(QString())) {
            return app.categories.value(0);
        }
    }
    return {};
}

QString AppModel::categoryIcon(const QString &key) const
{
    // A menu group may carry no .directory icon, so guard the empty value too
    // (QHash::value's default only covers an absent key).
    const QString icon = m_categoryInfo.value(key).icon;
    return icon.isEmpty() ? QStringLiteral("applications-other-symbolic") : icon;
}

// AppFilterModel is in appfiltermodel.cpp
