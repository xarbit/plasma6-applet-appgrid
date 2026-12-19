/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "menutreemodel.h"

#include "appurl.h"
#include "menuedits.h"
#include "menustore.h"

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
    const RootApps rootApps = withRootApps && !floor.isEmpty() ? RootApps::Also : RootApps::Normal;
    if (floor == m_rootPath && floor == m_path && rootApps == m_rootApps) {
        return;
    }
    m_rootApps = rootApps;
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
    m_rootApps = RootApps::Only;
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
        if (m_rootApps == RootApps::Only) {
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
    if (m_rootApps == RootApps::Also && m_path == m_rootPath) {
        appendApps(m_root.apps);
    }

    setRows(rows);
}

// --- Editing (docs/menu-editing.md) ---

void MenuTreeModel::setStore(MenuStore *store)
{
    if (m_store == store) {
        return;
    }
    m_store = store;
    Q_EMIT editableChanged();
}

void MenuTreeModel::setAllowEditing(bool allow)
{
    if (m_allowEditing == allow) {
        return;
    }
    m_allowEditing = allow;
    Q_EMIT editableChanged();
}

bool MenuTreeModel::applyEdit(const std::function<MenuDocument(MenuDocument)> &edit, const std::function<void(MenuTree::Node &)> &show)
{
    if (!isEditable()) {
        return false;
    }
    if (!m_store->edit([&edit](MenuDocument document) {
            return std::optional(edit(std::move(document)));
        })) {
        return false;
    }
    // Shown at once; KSycoca's rebuild replaces it moments later, and the
    // same rows then change nothing (setRows).
    show(m_root);
    rebuildRows();
    return true;
}

std::optional<MenuTree::AppLeaf> MenuTreeModel::leafIn(const QString &path, const QString &storageId) const
{
    if (const MenuTree::Node *node = MenuTree::findNode(m_root, path)) {
        for (const MenuTree::AppLeaf &leaf : node->apps) {
            if (leaf.storageId == storageId) {
                return leaf;
            }
        }
    }
    return std::nullopt;
}

bool MenuTreeModel::moveApps(const QStringList &storageIds, const QString &from, const QString &to)
{
    const QString source = MenuDocument::normalizedPath(from);
    const QString target = MenuDocument::normalizedPath(to);
    if (storageIds.isEmpty() || source == target || !MenuTree::findNode(m_root, target)) {
        return false;
    }
    // Each from where it is: a wrong folder would write an <Exclude> for
    // nothing, and the app would show by its file name until KSycoca reads.
    for (const QString &id : storageIds) {
        if (!leafIn(source, id)) {
            return false;
        }
    }
    return applyEdit(
        [&](MenuDocument document) {
            for (const QString &id : storageIds) {
                document = MenuEdits::moveApp(std::move(document), id, source, target);
            }
            return document;
        },
        [&](MenuTree::Node &root) {
            for (const QString &id : storageIds) {
                const auto leaf = leafIn(source, id);
                MenuTree::removeApp(root, id, source);
                MenuTree::addApp(root, leaf.value_or(MenuTree::AppLeaf{id, id}), target);
            }
        });
}

bool MenuTreeModel::copyApps(const QStringList &storageIds, const QString &to)
{
    const QString target = MenuDocument::normalizedPath(to);
    if (storageIds.isEmpty() || !MenuTree::findNode(m_root, target)) {
        return false;
    }
    return applyEdit(
        [&](MenuDocument document) {
            for (const QString &id : storageIds) {
                document = MenuEdits::copyApp(std::move(document), id, target);
            }
            return document;
        },
        [&](MenuTree::Node &root) {
            for (const QString &id : storageIds) {
                const QStringList places = MenuTree::placesOf(root, id);
                const auto leaf = places.isEmpty() ? std::nullopt : leafIn(places.constFirst(), id);
                MenuTree::addApp(root, leaf.value_or(MenuTree::AppLeaf{id, id}), target);
            }
        });
}

bool MenuTreeModel::removeApps(const QStringList &storageIds, const QString &from)
{
    const QString source = MenuDocument::normalizedPath(from);
    // Only an app that stays in another folder.
    QStringList elsewhere;
    for (const QString &id : storageIds) {
        const QStringList places = MenuTree::placesOf(m_root, id);
        if (places.contains(source) && places.size() > 1) {
            elsewhere << id;
        }
    }
    if (elsewhere.isEmpty()) {
        return false;
    }
    return applyEdit(
        [&](MenuDocument document) {
            for (const QString &id : std::as_const(elsewhere)) {
                document = MenuEdits::removeApp(std::move(document), id, source);
            }
            return document;
        },
        [&](MenuTree::Node &root) {
            for (const QString &id : std::as_const(elsewhere)) {
                MenuTree::removeApp(root, id, source);
            }
        });
}

QStringList MenuTreeModel::placesOf(const QString &storageId) const
{
    return MenuTree::placesOf(m_root, storageId);
}
