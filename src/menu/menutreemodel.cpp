/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "menu/menutreemodel.h"

#include "apps/appurl.h"
#include "common/iconname.h"
#include "menu/menuedits.h"
#include "menu/menustore.h"

#include <KLocalizedString>

#include <algorithm>
#include <utility>

MenuTreeModel::MenuTreeModel(QObject *parent)
    : AbstractGroupedModel(parent)
{
}

void MenuTreeModel::setTree(MenuTree::Node root)
{
    m_root = std::move(root);
    m_unallocated = m_store ? m_store->unallocatedMenus() : QSet<QString>();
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
    // A category tab with no menu folder of its own - the root apps'
    // "Other" - rooted the view at "" and showed the whole menu.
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

void MenuTreeModel::goTo(const QString &path)
{
    QString target = path;
    if (!target.isEmpty() && !target.endsWith(QLatin1Char('/'))) {
        target += QLatin1Char('/');
    }
    // Only up the trail: a group below the floor the open one lies in.
    if (target == m_path || target == m_rootPath || !target.startsWith(m_rootPath) || !m_path.startsWith(target) || !MenuTree::findNode(m_root, target)) {
        return;
    }
    m_path = std::move(target);
    rebuildRows();
    Q_EMIT pathChanged();
}

QVariantList MenuTreeModel::trail() const
{
    QVariantList levels;
    if (m_path == m_rootPath) {
        return levels;
    }
    for (QString path = MenuTree::parentPath(m_path); path.startsWith(m_rootPath) && path != m_rootPath; path = MenuTree::parentPath(path)) {
        // A group whose parent is missing hangs off the menu itself: no
        // level of its own between the two, so no crumb for it.
        if (const MenuTree::Node *node = MenuTree::findNode(m_root, path)) {
            levels.prepend(QVariantMap{{QStringLiteral("path"), path}, {QStringLiteral("name"), node->name}});
        }
    }
    return levels;
}

QString MenuTreeModel::currentFolderName() const
{
    const MenuTree::Node *node = MenuTree::findNode(m_root, m_path);
    return node ? node->name : QString();
}

QVariantList MenuTreeModel::categories() const
{
    QVariantList out;
    for (const MenuTree::Node &child : m_root.folders) {
        out.append(QVariantMap{{QStringLiteral("path"), child.relPath}, {QStringLiteral("name"), child.name}, {QStringLiteral("icon"), child.icon}});
    }
    return out;
}

void MenuTreeModel::rebuildRows()
{
    // Every change of the tree comes through here (and the folder shown):
    // the tabs follow when theirs changed - not on every step of a
    // navigation, which would rebuild the tab just clicked.
    if (QVariantList now = categories(); now != m_categories) {
        m_categories = std::move(now);
        Q_EMIT categoriesChanged();
    }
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
    // The menu-root apps joined to this category, at its floor.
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
    m_unallocated = m_store ? m_store->unallocatedMenus() : QSet<QString>();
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

bool MenuTreeModel::sharesDirectoryFile(const MenuTree::Node &node) const
{
    if (node.directoryFile.isEmpty()) {
        return false;
    }
    int naming = 0;
    const auto walk = [&](const auto &self, const MenuTree::Node &at) -> void {
        for (const MenuTree::Node &child : at.folders) {
            naming += child.directoryFile == node.directoryFile ? 1 : 0;
            self(self, child);
        }
    };
    walk(walk, m_root);
    return naming > 1;
}

bool MenuTreeModel::applyEdit(const std::function<MenuDocument(MenuDocument)> &edit, const std::function<void(MenuTree::Node &)> &show)
{
    if (!isEditable()) {
        return false;
    }
    // The edit runs once, before the show: some set there what the show
    // does (the target's <Layout>, moveApps).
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

namespace
{
// A group without a layout in the user's file as KDE sorts it: by name,
// case aside - the system menu's <DefaultLayout> merges the files by name,
// and its own <Layout>s list only apps long gone (KOffice's).
// ponytail: localeAwareCompare, not KService's own sort key; a name the two
// order apart shows elsewhere until KSycoca's rebuild.
void showByName(MenuTree::Node &root, const QString &path)
{
    if (MenuTree::Node *node = MenuTree::findNode(root, path)) {
        std::stable_sort(node->apps.begin(), node->apps.end(), [](const MenuTree::AppLeaf &a, const MenuTree::AppLeaf &b) {
            return QString::localeAwareCompare(a.name.toLower(), b.name.toLower()) < 0;
        });
    }
}
}

bool MenuTreeModel::moveApps(const QStringList &storageIds, const QString &from, const QString &to)
{
    const QString source = MenuDocument::normalizedPath(from);
    const QString target = MenuDocument::normalizedPath(to);
    if (storageIds.isEmpty() || source == target || !MenuTree::findNode(m_root, target) || !acceptsApps(target)) {
        return false;
    }
    // Each from where it is: a wrong folder would write an <Exclude> for
    // nothing, and the app would show by its file name until KSycoca reads.
    for (const QString &id : storageIds) {
        if (!leafIn(source, id)) {
            return false;
        }
    }
    QStringList layout; // set by the edit, which reads the menu file
    return applyEdit(
        [&](MenuDocument document) {
            layout = layoutWith(document, target, storageIds);
            for (const QString &id : storageIds) {
                document = MenuEdits::moveApp(std::move(document), id, source, target);
            }
            return layout.isEmpty() ? document : MenuEdits::reorder(std::move(document), target, layout);
        },
        [&](MenuTree::Node &root) {
            for (const QString &id : storageIds) {
                const auto leaf = leafIn(source, id);
                MenuTree::removeApp(root, id, source);
                MenuTree::addApp(root, leaf.value_or(MenuTree::AppLeaf{id, id}), target);
            }
            if (layout.isEmpty()) {
                showByName(root, target);
            }
        });
}

bool MenuTreeModel::moveAppsUnder(const QStringList &storageIds, const QString &scope, const QString &to)
{
    const QString under = MenuDocument::normalizedPath(scope);
    const QString target = MenuDocument::normalizedPath(to);
    if (storageIds.isEmpty() || !MenuTree::findNode(m_root, target) || !acceptsApps(target)) {
        return false;
    }
    // Per app: the groups under the scope it leaves, and whether it is in
    // the target already.
    struct Leaving {
        QString id;
        QStringList from;
        bool inTarget = false;
    };
    QList<Leaving> leaving;
    QStringList arriving;
    for (const QString &id : storageIds) {
        Leaving app{id, {}, false};
        for (const QString &place : placesOf(id)) {
            if (place == target) {
                app.inTarget = true;
            } else if (place.startsWith(under)) {
                app.from << place;
            }
        }
        if (!app.from.isEmpty() || !app.inTarget) {
            leaving << app;
        }
        if (!app.inTarget) {
            arriving << id;
        }
    }
    if (leaving.isEmpty()) {
        return false;
    }
    QStringList layout; // set by the edit, which reads the menu file
    return applyEdit(
        [&](MenuDocument document) {
            layout = layoutWith(document, target, arriving);
            for (const Leaving &app : std::as_const(leaving)) {
                for (const QString &place : app.from) {
                    document = MenuEdits::removeApp(std::move(document), app.id, place);
                }
                if (!app.inTarget) {
                    document = MenuEdits::copyApp(std::move(document), app.id, target);
                }
            }
            return layout.isEmpty() ? document : MenuEdits::reorder(std::move(document), target, layout);
        },
        [&](MenuTree::Node &root) {
            for (const Leaving &app : std::as_const(leaving)) {
                std::optional<MenuTree::AppLeaf> leaf;
                for (const QString &place : app.from) {
                    if (!leaf) {
                        leaf = leafIn(place, app.id);
                    }
                    MenuTree::removeApp(root, app.id, place);
                }
                if (!app.inTarget) {
                    MenuTree::addApp(root, leaf.value_or(MenuTree::AppLeaf{app.id, app.id}), target);
                }
            }
            if (layout.isEmpty()) {
                showByName(root, target);
            }
        });
}

bool MenuTreeModel::copyApps(const QStringList &storageIds, const QString &to)
{
    const QString target = MenuDocument::normalizedPath(to);
    if (storageIds.isEmpty() || !MenuTree::findNode(m_root, target) || !acceptsApps(target)) {
        return false;
    }
    QStringList layout; // set by the edit, which reads the menu file
    return applyEdit(
        [&](MenuDocument document) {
            layout = layoutWith(document, target, storageIds);
            for (const QString &id : storageIds) {
                document = MenuEdits::copyApp(std::move(document), id, target);
            }
            return layout.isEmpty() ? document : MenuEdits::reorder(std::move(document), target, layout);
        },
        [&](MenuTree::Node &root) {
            for (const QString &id : storageIds) {
                const QStringList places = MenuTree::placesOf(root, id);
                const auto leaf = places.isEmpty() ? std::nullopt : leafIn(places.constFirst(), id);
                MenuTree::addApp(root, leaf.value_or(MenuTree::AppLeaf{id, id}), target);
            }
            if (layout.isEmpty()) {
                showByName(root, target);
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

// --- Editing groups ---

QSet<QString> MenuTreeModel::groupNamesIn(const QString &path) const
{
    QSet<QString> out;
    if (const MenuTree::Node *node = MenuTree::findNode(m_root, path)) {
        for (const MenuTree::Node &child : node->folders) {
            out.insert(child.relPath.section(QLatin1Char('/'), -2, -2));
        }
    }
    return out;
}

void MenuTreeModel::followFolder(const QString &from, const QString &to)
{
    const auto moved = [&](const QString &path) {
        if (!path.startsWith(from)) {
            return path;
        }
        return to.isEmpty() ? MenuTree::parentPath(from) : to + path.mid(from.size());
    };
    m_rootPath = moved(m_rootPath);
    m_path = moved(m_path);
}

QString MenuTreeModel::createGroup(const QString &parent, const QString &name, const QStringList &storageIds, const QString &icon)
{
    const QString at = MenuDocument::normalizedPath(parent);
    // Not with apps where none goes, as every other way in: a new group
    // inside the menu's "Lost & Found" takes them out of it. An empty one
    // is only a group.
    if (!isEditable() || name.trimmed().isEmpty() || !MenuTree::findNode(m_root, at) || (!storageIds.isEmpty() && !acceptsApps(at))) {
        return {};
    }
    QStringList members;
    for (const QString &id : storageIds) {
        if (leafIn(at, id)) {
            members << id;
        }
    }
    // Its .directory first, the menu file after it (KSycoca sees only that).
    // Should the menu file then fail to be written, the file is left named
    // by nothing - harmless, and gone with the next restore.
    const QString file = m_store->writeNewDirectory(name, icon);
    if (file.isEmpty()) {
        return {};
    }
    QString path;
    const bool written = m_store->edit([&](MenuDocument document) {
        auto created = MenuEdits::createGroup(std::move(document), at, name, groupNamesIn(at), file);
        path = created.path;
        for (const QString &id : std::as_const(members)) {
            created.document = MenuEdits::moveApp(std::move(created.document), id, at, path);
        }
        return std::optional(std::move(created.document));
    });
    if (!written) {
        return {};
    }
    MenuTree::Node group;
    group.relPath = path;
    group.name = name.trimmed();
    group.icon = IconName::safe(icon);
    group.directoryFile = file;
    for (const QString &id : std::as_const(members)) {
        group.apps.push_back(leafIn(at, id).value_or(MenuTree::AppLeaf{id, id}));
        MenuTree::removeApp(m_root, id, at);
    }
    MenuTree::addFolder(m_root, std::move(group), at);
    rebuildRows();
    return path;
}

bool MenuTreeModel::editGroup(const QString &path, const QString &name, const QString &icon)
{
    MenuTree::Node *node = MenuTree::findNode(m_root, MenuDocument::normalizedPath(path));
    if (!isEditable() || !node || node->relPath.isEmpty()) {
        return false;
    }
    const QString newName = name.trimmed();
    const std::optional<QString> renamed = !newName.isEmpty() && newName != node->name ? std::optional(newName) : std::nullopt;
    const std::optional<QString> iconed = !icon.isEmpty() && icon != node->icon ? std::optional(icon) : std::nullopt;
    if (!renamed && !iconed) {
        return false;
    }
    // Its file names other groups too (a package's "More" in several
    // categories): one of its own, the others keep theirs.
    if (sharesDirectoryFile(*node)) {
        const QString own = m_store->setGroupLookApart(node->relPath, node->directoryFile, renamed, iconed);
        if (own.isEmpty()) {
            return false;
        }
        node->directoryFile = own;
    } else if (const auto named = m_store->setGroupLook(node->relPath, node->directoryFile, renamed, iconed)) {
        // A group without a file has one now: the next edit changes it.
        node->directoryFile = *named;
    } else {
        return false;
    }
    if (renamed) {
        node->name = *renamed;
    }
    if (iconed) {
        node->icon = IconName::safe(*iconed);
    }
    rebuildRows();
    Q_EMIT pathChanged(); // currentFolderName
    return true;
}

bool MenuTreeModel::renameGroup(const QString &path, const QString &name)
{
    return editGroup(path, name, QString());
}

bool MenuTreeModel::setGroupIcon(const QString &path, const QString &icon)
{
    return editGroup(path, QString(), icon);
}

QVariantList MenuTreeModel::savedStates() const
{
    QVariantList out;
    if (!m_store) {
        return out;
    }
    const QStringList current = m_store->currentStates();
    for (const MenuStore::SavedState &state : m_store->savedStates()) {
        // The first one always: the way back to before AppGrid, kept for
        // good, listed for good.
        if (state.first || !current.contains(state.id)) {
            out.append(
                QVariantMap{{QStringLiteral("id"), state.id}, {QStringLiteral("when"), state.when.toLocalTime()}, {QStringLiteral("first"), state.first}});
        }
    }
    return out;
}

void MenuTreeModel::endEditPhase()
{
    if (m_store) {
        m_store->endEditPhase();
    }
}

bool MenuTreeModel::restoreState(const QString &id)
{
    return m_store && m_store->restoreState(id);
}

namespace
{
// A group's apps @p current with the ones @p wanted lists in its order, on
// the places they had: one it does not list - an app hidden in AppGrid,
// which the sections do not show - stays where it was. Put at the end, it
// moved there with every drag.
QStringList orderedApps(const QStringList &current, const QStringList &wanted)
{
    QStringList listed;
    for (const QString &id : wanted) {
        if (current.contains(id) && !listed.contains(id)) {
            listed << id;
        }
    }
    QStringList apps = current;
    qsizetype next = 0;
    for (QString &id : apps) {
        if (listed.contains(id)) {
            id = listed.at(next++);
        }
    }
    return apps;
}

// The <Layout> name of a group: "Arcade/" for "Games/Arcade/".
QString layoutName(const QString &relPath)
{
    return relPath.section(QLatin1Char('/'), -2, -2) + QLatin1Char('/');
}

// The <Layout> order of @p node with its groups in @p folders' order (as
// layoutName()s) and its apps in @p apps': the mix the menu has kept - each
// group's place a group's, the rest the apps', in turn - and what is new at
// the end. Groups first, then apps, lost a mix (kmenuedit's "Sort All by
// Name") in every launcher; so where a place is not known (a group made
// since the menu was read).
QStringList layoutOrder(const MenuTree::Node &node, const QStringList &folders, const QStringList &apps)
{
    QList<int> groupPlaces;
    for (const MenuTree::Node &folder : node.folders) {
        if (folder.position < 0) {
            return QStringList(folders) << apps;
        }
        groupPlaces << folder.position;
    }
    const int last = groupPlaces.isEmpty() ? -1 : *std::max_element(groupPlaces.cbegin(), groupPlaces.cend());
    QStringList order;
    qsizetype nextFolder = 0;
    qsizetype nextApp = 0;
    for (int place = 0; place <= last; ++place) {
        if (groupPlaces.contains(place)) {
            if (nextFolder < folders.size()) {
                order << folders.at(nextFolder++);
            }
        } else if (nextApp < apps.size()) {
            order << apps.at(nextApp++);
        }
    }
    return order << folders.mid(nextFolder) << apps.mid(nextApp);
}

// The same with @p node's groups as they are.
QStringList layoutOrder(const MenuTree::Node &node, const QStringList &apps)
{
    QStringList folders;
    for (const MenuTree::Node &folder : node.folders) {
        folders << layoutName(folder.relPath);
    }
    return layoutOrder(node, folders, apps);
}

QStringList appIdsOf(const MenuTree::Node &node)
{
    QStringList ids;
    for (const MenuTree::AppLeaf &app : node.apps) {
        ids << app.storageId;
    }
    return ids;
}
}

QStringList MenuTreeModel::layoutWith(const MenuDocument &document, const QString &target, const QStringList &storageIds) const
{
    const MenuTree::Node *node = MenuTree::findNode(m_root, target);
    if (!node || !document.hasLayout(target)) {
        return {};
    }
    QStringList apps = appIdsOf(*node);
    for (const QString &id : storageIds) {
        if (!apps.contains(id)) {
            apps << id;
        }
    }
    return layoutOrder(*node, apps);
}

bool MenuTreeModel::placeApps(const QString &path, const QStringList &storageIds)
{
    const QString at = MenuDocument::normalizedPath(path);
    const MenuTree::Node *node = MenuTree::findNode(m_root, at);
    if (!node) {
        return false;
    }
    const QStringList current = appIdsOf(*node);
    const QStringList apps = orderedApps(current, storageIds);
    if (apps == current) {
        return false;
    }
    const QStringList order = layoutOrder(*node, apps);
    return applyEdit(
        [&](MenuDocument document) {
            return MenuEdits::reorder(std::move(document), at, order);
        },
        [&](MenuTree::Node &root) {
            if (MenuTree::Node *shown = MenuTree::findNode(root, at)) {
                std::stable_sort(shown->apps.begin(), shown->apps.end(), [&](const MenuTree::AppLeaf &a, const MenuTree::AppLeaf &b) {
                    return apps.indexOf(a.storageId) < apps.indexOf(b.storageId);
                });
            }
        });
}

bool MenuTreeModel::putApps(const QStringList &storageIds, const QString &from, const QString &to, const QStringList &order, bool copy)
{
    const QString source = MenuDocument::normalizedPath(from);
    const QString target = MenuDocument::normalizedPath(to);
    const MenuTree::Node *node = MenuTree::findNode(m_root, target);
    if (storageIds.isEmpty() || (!copy && source == target) || !node || !acceptsApps(target)) {
        return false;
    }
    for (const QString &id : storageIds) {
        if (!copy && !leafIn(source, id)) {
            return false;
        }
    }
    // The target's apps once they are in it, in the order shown.
    QStringList after = appIdsOf(*node);
    for (const QString &id : storageIds) {
        if (!after.contains(id)) {
            after << id;
        }
    }
    const QStringList apps = orderedApps(after, order);
    const QStringList layout = layoutOrder(*node, apps);
    return applyEdit(
        [&](MenuDocument document) {
            for (const QString &id : storageIds) {
                document = copy ? MenuEdits::copyApp(std::move(document), id, target) : MenuEdits::moveApp(std::move(document), id, source, target);
            }
            return MenuEdits::reorder(std::move(document), target, layout);
        },
        [&](MenuTree::Node &root) {
            for (const QString &id : storageIds) {
                const QStringList places = MenuTree::placesOf(root, id);
                const auto leaf = copy ? (places.isEmpty() ? std::nullopt : leafIn(places.constFirst(), id)) : leafIn(source, id);
                if (!copy) {
                    MenuTree::removeApp(root, id, source);
                }
                if (!places.contains(target)) {
                    MenuTree::addApp(root, leaf.value_or(MenuTree::AppLeaf{id, id}), target);
                }
            }
            if (MenuTree::Node *shown = MenuTree::findNode(root, target)) {
                std::stable_sort(shown->apps.begin(), shown->apps.end(), [&](const MenuTree::AppLeaf &a, const MenuTree::AppLeaf &b) {
                    return apps.indexOf(a.storageId) < apps.indexOf(b.storageId);
                });
            }
        });
}

bool MenuTreeModel::placeGroup(const QString &path, const QString &before)
{
    const QString at = MenuDocument::normalizedPath(path);
    const QString beside = MenuDocument::normalizedPath(before);
    const QString parent = at.section(QLatin1Char('/'), 0, -3, QString::SectionIncludeTrailingSep);
    const MenuTree::Node *node = MenuTree::findNode(m_root, parent);
    if (at.isEmpty() || at == beside || !node) {
        return false;
    }
    QStringList folders;
    for (const MenuTree::Node &child : node->folders) {
        folders << child.relPath;
    }
    if (!folders.contains(at) || (!beside.isEmpty() && !folders.contains(beside))) {
        return false;
    }
    QStringList placed = folders;
    placed.removeOne(at);
    placed.insert(beside.isEmpty() ? placed.size() : placed.indexOf(beside), at);
    if (placed == folders) {
        return false;
    }
    // The parent's apps where they are: a mix of groups and apps the menu
    // keeps stays one, as a drag in the grid keeps it - groups first, then
    // apps, lost it in every launcher.
    QStringList folderNames;
    for (const QString &folder : std::as_const(placed)) {
        folderNames << layoutName(folder);
    }
    const QStringList order = layoutOrder(*node, folderNames, appIdsOf(*node));
    return applyEdit(
        [&](MenuDocument document) {
            return MenuEdits::reorder(std::move(document), parent, order);
        },
        [&](MenuTree::Node &root) {
            if (MenuTree::Node *shown = MenuTree::findNode(root, parent)) {
                std::stable_sort(shown->folders.begin(), shown->folders.end(), [&](const MenuTree::Node &a, const MenuTree::Node &b) {
                    return placed.indexOf(a.relPath) < placed.indexOf(b.relPath);
                });
            }
        });
}

QString MenuTreeModel::moveGroup(const QString &path, const QString &into)
{
    const QString from = MenuDocument::normalizedPath(path);
    const QString target = MenuDocument::normalizedPath(into);
    if (!isEditable() || from.isEmpty() || !MenuTree::findNode(m_root, from) || !MenuTree::findNode(m_root, target)) {
        return {};
    }
    QString newPath;
    const bool written = m_store->edit([&](MenuDocument document) -> std::optional<MenuDocument> {
        auto moved = MenuEdits::moveGroup(std::move(document), from, target, groupNamesIn(target));
        if (!moved) {
            return std::nullopt;
        }
        newPath = moved->path;
        return std::move(moved->document);
    });
    if (!written) {
        return {};
    }
    std::optional<MenuTree::Node> group = MenuTree::takeFolder(m_root, from);
    if (group) {
        group->relPath = newPath;
        // Its place was the old parent's: in the new one it has none yet.
        group->position = -1;
        MenuTree::addFolder(m_root, std::move(*group), target);
    }
    followFolder(from, newPath);
    rebuildRows();
    Q_EMIT pathChanged();
    Q_EMIT groupMoved(from, newPath);
    return newPath;
}

bool MenuTreeModel::isChangedGroup(const QString &path) const
{
    const MenuTree::Node *node = MenuTree::findNode(m_root, MenuDocument::normalizedPath(path));
    return m_store && node && m_store->hasChanges(node->relPath, node->directoryFile);
}

bool MenuTreeModel::hasOwnOrder(const QString &path) const
{
    return m_store && m_store->hasOwnOrder(MenuDocument::normalizedPath(path));
}

bool MenuTreeModel::canDeleteGroup(const QString &path) const
{
    const QString at = MenuDocument::normalizedPath(path);
    if (at.isEmpty() || !MenuTree::findNode(m_root, at)) {
        return false;
    }
    return std::none_of(m_unallocated.cbegin(), m_unallocated.cend(), [&](const QString &unallocated) {
        return unallocated.startsWith(at);
    });
}

bool MenuTreeModel::deleteGroup(const QString &path)
{
    const QString at = MenuDocument::normalizedPath(path);
    if (!canDeleteGroup(at)) {
        return false;
    }
    const bool deleted = applyEdit(
        [&](MenuDocument document) {
            return MenuEdits::deleteGroup(std::move(document), at);
        },
        [&](MenuTree::Node &root) {
            MenuTree::takeFolder(root, at);
            // Open inside it: its parent shows.
            followFolder(at, QString());
        });
    if (deleted) {
        Q_EMIT pathChanged();
    }
    return deleted;
}

bool MenuTreeModel::restoreGroup(const QString &path)
{
    const MenuTree::Node *node = MenuTree::findNode(m_root, MenuDocument::normalizedPath(path));
    if (!isEditable() || !node || node->relPath.isEmpty() || !m_store->restoreGroup(node->relPath, node->directoryFile, sharesDirectoryFile(*node))) {
        return false;
    }
    return true;
}

bool MenuTreeModel::sortGroup(const QString &path)
{
    const QString at = MenuDocument::normalizedPath(path);
    if (!MenuTree::findNode(m_root, at)) {
        return false;
    }
    return applyEdit(
        [&](MenuDocument document) {
            return MenuEdits::sortByName(std::move(document), at);
        },
        [](MenuTree::Node &) { });
}

// --- Reordering by dragging ---

std::pair<int, int> MenuTreeModel::kindRange(int row) const
{
    const QList<Row> &rows = visibleRows();
    int folders = 0;
    while (folders < rows.size() && rows.at(folders).type == Folder) {
        ++folders;
    }
    return row < folders ? std::pair{0, folders} : std::pair{folders, static_cast<int>(rows.size())};
}

bool MenuTreeModel::beginDrag(int row)
{
    cancelDrag();
    // Not where the rows mix two menus: the order of one would be written
    // with the other's apps in it.
    const bool mixed = m_rootApps == RootApps::Only || (m_rootApps == RootApps::Also && m_path == m_rootPath);
    if (!isEditable() || mixed || row < 0 || row >= rowCount()) {
        return false;
    }
    const Row &entry = visibleRows().at(row);
    m_dragKey = entry.type == Folder ? entry.folderId : entry.favoriteId;
    Q_EMIT draggingChanged();
    return true;
}

int MenuTreeModel::dragRow() const
{
    if (m_dragKey.isEmpty()) {
        return -1;
    }
    const QList<Row> &rows = visibleRows();
    for (int row = 0; row < rows.size(); ++row) {
        if (rows.at(row).folderId == m_dragKey || rows.at(row).favoriteId == m_dragKey) {
            return row;
        }
    }
    return -1;
}

void MenuTreeModel::dragTo(int row)
{
    const int from = dragRow();
    if (from < 0 || row < 0 || row >= rowCount()) {
        return;
    }
    const auto [first, end] = kindRange(from);
    const int to = std::clamp(row, first, end - 1);
    if (to != from) {
        moveRowAt(from, to);
    }
}

namespace
{
// @p all in their order, the ones @p shown lists put in its order on the
// places they had: what is not shown (an app hidden in AppGrid, an empty
// group hidden) stays where it was.
QStringList reorderedShown(const QStringList &all, const QStringList &shown)
{
    QStringList out = all;
    qsizetype next = 0;
    for (QString &entry : out) {
        if (shown.contains(entry)) {
            entry = shown.at(next++);
        }
    }
    return out;
}
}

void MenuTreeModel::commitDrag()
{
    if (m_dragKey.isEmpty()) {
        return;
    }
    m_dragKey.clear();
    Q_EMIT draggingChanged();
    const QString at = m_path;
    const MenuTree::Node *node = MenuTree::findNode(m_root, at);
    if (!node) {
        rebuildRows();
        return;
    }
    QStringList shownFolders;
    QStringList shownApps;
    for (const Row &row : visibleRows()) {
        if (row.type == Folder) {
            shownFolders << row.folderId;
        } else {
            shownApps << AppUrl::stripScheme(row.favoriteId);
        }
    }
    // The whole group's order, not the shown one's alone: what AppGrid does
    // not show keeps its place in every other launcher (it went first
    // there).
    QStringList allFolders;
    for (const MenuTree::Node &folder : node->folders) {
        allFolders << folder.relPath;
    }
    QStringList allApps;
    for (const MenuTree::AppLeaf &app : node->apps) {
        allApps << app.storageId;
    }
    const QStringList folders = reorderedShown(allFolders, shownFolders);
    const QStringList apps = reorderedShown(allApps, shownApps);
    // Let go where it began: nothing to write (a fixed <Layout> put the
    // apps installed later first).
    if (folders == allFolders && apps == allApps) {
        rebuildRows();
        return;
    }
    QStringList folderNames;
    for (const QString &folder : folders) {
        folderNames << layoutName(folder);
    }
    const QStringList order = layoutOrder(*node, folderNames, apps);
    const bool written = applyEdit(
        [&](MenuDocument document) {
            return MenuEdits::reorder(std::move(document), at, order);
        },
        [&](MenuTree::Node &root) {
            MenuTree::Node *shown = MenuTree::findNode(root, at);
            if (!shown) {
                return;
            }
            std::stable_sort(shown->folders.begin(), shown->folders.end(), [&](const MenuTree::Node &a, const MenuTree::Node &b) {
                return folders.indexOf(a.relPath) < folders.indexOf(b.relPath);
            });
            std::stable_sort(shown->apps.begin(), shown->apps.end(), [&](const MenuTree::AppLeaf &a, const MenuTree::AppLeaf &b) {
                return apps.indexOf(a.storageId) < apps.indexOf(b.storageId);
            });
        });
    if (!written) {
        rebuildRows();
    }
}

void MenuTreeModel::cancelDrag()
{
    if (m_dragKey.isEmpty()) {
        return;
    }
    m_dragKey.clear();
    rebuildRows();
    Q_EMIT draggingChanged();
}

bool MenuTreeModel::moveEntry(int fromRow, int toRow)
{
    if (!beginDrag(fromRow)) {
        return false;
    }
    dragTo(toRow);
    if (dragRow() == fromRow) {
        cancelDrag();
        return false;
    }
    commitDrag();
    return true;
}

// --- The gestures' edits ---

void MenuTreeModel::addToFolder(const QString &folderId, const QString &sid)
{
    moveApps({sid}, m_path, folderId);
}

QString MenuTreeModel::createFolderFromMembers(const QStringList &sids, const QString &name)
{
    // The menu's are categories (docs/menu-editing.md, Wording).
    return createGroup(m_path, name.isEmpty() ? i18nd("dev.xarbit.appgrid", "New Category") : name, sids);
}

bool MenuTreeModel::moveFolderInto(const QString &folderId, const QString &intoFolderId)
{
    return !moveGroup(folderId, intoFolderId).isEmpty();
}

QString MenuTreeModel::folderOfMember(const QString &sid) const
{
    const MenuTree::Node *node = MenuTree::findNode(m_root, m_path);
    if (!node) {
        return {};
    }
    for (const MenuTree::Node &child : node->folders) {
        if (leafIn(child.relPath, sid)) {
            return child.relPath;
        }
    }
    return leafIn(m_path, sid) ? m_path : QString();
}

bool MenuTreeModel::acceptsApps(const QString &folderId) const
{
    return !m_unallocated.contains(MenuDocument::normalizedPath(folderId));
}

QVariantList MenuTreeModel::groups() const
{
    QVariantList out;
    const auto walk = [&](const auto &self, const MenuTree::Node &node, int depth) -> void {
        for (const MenuTree::Node &child : node.folders) {
            out.append(QVariantMap{
                {QStringLiteral("path"), child.relPath},
                {QStringLiteral("name"), child.name},
                {QStringLiteral("icon"), child.icon},
                {QStringLiteral("depth"), depth},
                {QStringLiteral("takesApps"), acceptsApps(child.relPath)},
            });
            self(self, child, depth + 1);
        }
    };
    walk(walk, m_root, 1);
    return out;
}

int MenuTreeModel::appCount(const QString &path) const
{
    const MenuTree::Node *node = MenuTree::findNode(m_root, MenuDocument::normalizedPath(path));
    if (!node) {
        return 0;
    }
    QSet<QString> apps;
    const auto walk = [&apps](const auto &self, const MenuTree::Node &at) -> void {
        for (const MenuTree::AppLeaf &leaf : at.apps) {
            apps.insert(leaf.storageId);
        }
        for (const MenuTree::Node &child : at.folders) {
            self(self, child);
        }
    };
    walk(walk, *node);
    return static_cast<int>(apps.size());
}

bool MenuTreeModel::isOwnGroup(const QString &path) const
{
    const MenuTree::Node *node = MenuTree::findNode(m_root, MenuDocument::normalizedPath(path));
    return node && !node->relPath.isEmpty() && m_store && m_store->isOwnDirectoryFile(node->directoryFile);
}
