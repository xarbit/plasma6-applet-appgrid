/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "menutreemodel.h"

#include "appurl.h"

#include <utility>

MenuTreeModel::MenuTreeModel(QObject *parent)
    : AbstractGroupedModel(parent)
{
}

void MenuTreeModel::setTree(MenuTree::Node root)
{
    m_root = std::move(root);
    // Every KSycoca change rebuilds the tree (an install, a menu edit): keep
    // the open folder and the category floor while they still exist, rather
    // than throwing the user back to the top.
    if (!m_rootPath.isEmpty() && !MenuTree::findNode(m_root, m_rootPath)) {
        m_rootPath.clear();
    }
    if (!m_path.isEmpty() && (!MenuTree::findNode(m_root, m_path) || !m_path.startsWith(m_rootPath))) {
        m_path = m_rootPath;
    }
    rebuildRows();
    Q_EMIT pathChanged();
}

void MenuTreeModel::setRootPath(const QString &relPath, bool withRootApps)
{
    // Normalise the floor (trailing slash; empty = all categories). An unknown
    // path falls back to the all-categories root.
    QString floor;
    if (!relPath.isEmpty()) {
        floor = relPath.endsWith(QLatin1Char('/')) ? relPath : relPath + QLatin1Char('/');
        if (!MenuTree::findNode(m_root, floor)) {
            floor.clear();
        }
    }
    withRootApps = withRootApps && !floor.isEmpty();
    if (floor == m_rootPath && floor == m_path && !m_rootAppsOnly && withRootApps == m_withRootApps) {
        return;
    }
    m_rootAppsOnly = false;
    m_withRootApps = withRootApps;
    m_rootPath = floor;
    m_path = std::move(floor);
    rebuildRows();
    Q_EMIT pathChanged();
}

void MenuTreeModel::showRootApps()
{
    // A category tab with no menu folder of its own - the root apps' "Other" -
    // rooted the view at "" and showed the whole menu (review 2026-12-14,
    // A1-DS).
    m_rootAppsOnly = true;
    m_withRootApps = false;
    m_rootPath.clear();
    m_path.clear();
    rebuildRows();
    Q_EMIT pathChanged();
}

void MenuTreeModel::setHideEmpty(bool enabled)
{
    if (m_hideEmpty == enabled) {
        return;
    }
    m_hideEmpty = enabled;
    rebuildRows();
    Q_EMIT hideEmptyChanged();
}

void MenuTreeModel::enterFolder(const QString &relPath)
{
    if (relPath.isEmpty()) {
        return;
    }
    // KServiceGroup relPaths carry a trailing slash; the category bar's stored
    // menu path does not. Normalise so either form enters the same folder.
    const QString target = relPath.endsWith(QLatin1Char('/')) ? relPath : relPath + QLatin1Char('/');
    // Only below the floor: a folder outside the selected category would show
    // a listing the bar's category does not match, and Back would then jump
    // to the floor instead of the folder's parent.
    if (target == m_path || !target.startsWith(m_rootPath) || !MenuTree::findNode(m_root, target)) {
        return;
    }
    m_path = target;
    rebuildRows();
    Q_EMIT pathChanged();
}

QStringList MenuTreeModel::folderAppIds(const QString &relPath) const
{
    if (relPath.isEmpty()) {
        return {};
    }
    const QString path = relPath.endsWith(QLatin1Char('/')) ? relPath : relPath + QLatin1Char('/');
    const MenuTree::Node *node = MenuTree::findNode(m_root, path);
    if (!node) {
        return {};
    }
    QStringList ids;
    ids.reserve(int(node->apps.size()));
    for (const MenuTree::AppLeaf &app : node->apps) {
        if (!isHidden(app.storageId)) {
            ids.append(app.storageId);
        }
    }
    return ids;
}

void MenuTreeModel::setHiddenApps(const QStringList &storageIds)
{
    QSet<QString> hidden(storageIds.cbegin(), storageIds.cend());
    if (hidden == m_hidden) {
        return;
    }
    m_hidden = std::move(hidden);
    rebuildRows();
}

void MenuTreeModel::goBack()
{
    if (m_path == m_rootPath) {
        return;
    }
    QString parent = MenuTree::parentPath(m_path);
    // Never climb above the floor: the parent must still lie below it.
    if (!parent.startsWith(m_rootPath)) {
        parent = m_rootPath;
    }
    m_path = std::move(parent);
    rebuildRows();
    Q_EMIT pathChanged();
}

QString MenuTreeModel::currentFolderName() const
{
    const MenuTree::Node *node = MenuTree::findNode(m_root, m_path);
    return node ? node->name : QString();
}

void MenuTreeModel::rebuildRows()
{
    const MenuTree::Node *node = MenuTree::findNode(m_root, m_path);
    if (!node) {
        setRows({});
        return;
    }

    QList<Row> rows;
    rows.reserve(static_cast<int>(node->folders.size() + node->apps.size()));

    for (const MenuTree::Node &folder : node->folders) {
        if (m_rootAppsOnly) {
            break;
        }
        // previewMembers gathers the whole subtree, so an empty list means the
        // folder has no app anywhere under it — drop it when hiding empties.
        const QStringList members = MenuTree::previewMembers(folder, kPreviewMembers, [this](const QString &sid) {
            return isHidden(sid);
        });
        if (m_hideEmpty && members.isEmpty()) {
            continue;
        }
        Row row;
        row.type = Folder;
        row.folderId = folder.relPath;
        row.name = folder.name;
        row.members = members;
        rows.append(row);
    }
    const auto appendApps = [this, &rows](const std::vector<MenuTree::AppLeaf> &apps) {
        for (const MenuTree::AppLeaf &app : apps) {
            if (isHidden(app.storageId)) {
                continue;
            }
            Row row;
            row.type = App;
            row.favoriteId = AppUrl::toFavoriteId(app.storageId);
            row.name = app.name;
            rows.append(row);
        }
    };
    appendApps(node->apps);
    // The menu-root apps joined to this category, at its floor (A2-SO).
    if (m_withRootApps && m_path == m_rootPath) {
        appendApps(m_root.apps);
    }

    setRows(rows);
}
