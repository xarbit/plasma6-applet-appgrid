/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "menutreemodel.h"

#include "appurl.h"
#include "iconname.h"
#include "menuedits.h"
#include "menustore.h"

#include <KLocalizedString>
#include <QLocale>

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

QString MenuTreeModel::leafName(const QString &storageId) const
{
    const QStringList places = placesOf(storageId);
    const auto leaf = places.isEmpty() ? std::nullopt : leafIn(places.constFirst(), storageId);
    return leaf && !leaf->name.isEmpty() ? leaf->name : storageId;
}

QString MenuTreeModel::groupName(const QString &path) const
{
    const MenuTree::Node *node = MenuTree::findNode(m_root, path);
    return node && !node->name.isEmpty() ? node->name : path;
}

QString MenuTreeModel::appsNote(const QStringList &storageIds, const KLocalizedString &one, const KLocalizedString &many, const QStringList &groupNames) const
{
    KLocalizedString note = storageIds.size() == 1 ? one.subs(leafName(storageIds.constFirst())) : many.subs(storageIds.size());
    for (const QString &group : groupNames) {
        note = note.subs(group);
    }
    return note.toString();
}

QString MenuTreeModel::groupNote(const QString &path, const KLocalizedString &named, const KLocalizedString &top) const
{
    return path.isEmpty() ? top.toString() : named.subs(groupName(path)).toString();
}

QString MenuTreeModel::movedNote(const QStringList &storageIds, const QString &from, const QString &to) const
{
    if (from.isEmpty()) {
        return appsNote(
            storageIds,
            ki18ndc("dev.xarbit.appgrid", "@info %1 an app, %2 a category", "Moved “%1” from the top level to “%2”"),
            ki18ndcp("dev.xarbit.appgrid", "@info %2 a category", "Moved %1 app from the top level to “%2”", "Moved %1 apps from the top level to “%2”"),
            {groupName(to)});
    }
    if (to.isEmpty()) {
        return appsNote(
            storageIds,
            ki18ndc("dev.xarbit.appgrid", "@info %1 an app, %2 a category", "Moved “%1” from “%2” to the top level"),
            ki18ndcp("dev.xarbit.appgrid", "@info %2 a category", "Moved %1 app from “%2” to the top level", "Moved %1 apps from “%2” to the top level"),
            {groupName(from)});
    }
    return appsNote(storageIds,
                    ki18ndc("dev.xarbit.appgrid", "@info %1 an app, %2 and %3 categories", "Moved “%1” from “%2” to “%3”"),
                    ki18ndcp("dev.xarbit.appgrid", "@info %2 and %3 categories", "Moved %1 app from “%2” to “%3”", "Moved %1 apps from “%2” to “%3”"),
                    {groupName(from), groupName(to)});
}

QString MenuTreeModel::addedNote(const QStringList &storageIds, const QString &to) const
{
    if (to.isEmpty()) {
        return appsNote(storageIds,
                        ki18ndc("dev.xarbit.appgrid", "@info %1 an app", "Added “%1” to the top level"),
                        ki18ndp("dev.xarbit.appgrid", "Added %1 app to the top level", "Added %1 apps to the top level"),
                        {});
    }
    return appsNote(storageIds,
                    ki18ndc("dev.xarbit.appgrid", "@info %1 an app, %2 a category", "Added “%1” to “%2”"),
                    ki18ndcp("dev.xarbit.appgrid", "@info %2 a category", "Added %1 app to “%2”", "Added %1 apps to “%2”"),
                    {groupName(to)});
}

bool MenuTreeModel::applyEdit(const std::function<MenuDocument(MenuDocument)> &edit, const std::function<void(MenuTree::Node &)> &show, const QString &note)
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
    m_store->noteChange(note);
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
    const QString note = movedNote(storageIds, source, target);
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
        },
        note);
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
    const QString note = target.isEmpty()
        ? appsNote(storageIds,
                   ki18ndc("dev.xarbit.appgrid", "@info %1 an app", "Moved “%1” to the top level, out of every other category"),
                   ki18ndp("dev.xarbit.appgrid",
                           "Moved %1 app to the top level, out of every other category",
                           "Moved %1 apps to the top level, out of every other category"),
                   {})
        : appsNote(storageIds,
                   ki18ndc("dev.xarbit.appgrid", "@info %1 an app, %2 a category", "Moved “%1” to “%2”, out of every other category"),
                   ki18ndcp("dev.xarbit.appgrid",
                            "@info %2 a category",
                            "Moved %1 app to “%2”, out of every other category",
                            "Moved %1 apps to “%2”, out of every other category"),
                   {groupName(target)});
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
        },
        note);
}

bool MenuTreeModel::copyApps(const QStringList &storageIds, const QString &to)
{
    const QString target = MenuDocument::normalizedPath(to);
    if (storageIds.isEmpty() || !MenuTree::findNode(m_root, target) || !acceptsApps(target)) {
        return false;
    }
    const QString note = addedNote(storageIds, target);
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
        },
        note);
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
    const QString note = source.isEmpty()
        ? appsNote(elsewhere,
                   ki18ndc("dev.xarbit.appgrid", "@info %1 an app", "Removed “%1” from the top level"),
                   ki18ndp("dev.xarbit.appgrid", "Removed %1 app from the top level", "Removed %1 apps from the top level"),
                   {})
        : appsNote(elsewhere,
                   ki18ndc("dev.xarbit.appgrid", "@info %1 an app, %2 a category", "Removed “%1” from “%2”"),
                   ki18ndcp("dev.xarbit.appgrid", "@info %2 a category", "Removed %1 app from “%2”", "Removed %1 apps from “%2”"),
                   {groupName(source)});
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
        },
        note);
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
    if (!isEditable() || name.trimmed().isEmpty() || !MenuTree::findNode(m_root, at)) {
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
    m_store->noteChange(
        at.isEmpty()
            ? i18ndc("dev.xarbit.appgrid", "@info %1 a new category", "Made the category “%1” on the top level", name.trimmed())
            : i18ndc("dev.xarbit.appgrid", "@info %1 a new category, %2 the one it is in", "Made the category “%1” in “%2”", name.trimmed(), groupName(at)));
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
    // categories): one of its own, the others keep theirs (K3).
    if (sharesDirectoryFile(*node)) {
        const QString own = m_store->setGroupLookApart(node->relPath, node->directoryFile, renamed, iconed);
        if (own.isEmpty()) {
            return false;
        }
        node->directoryFile = own;
    } else if (const auto named = m_store->setGroupLook(node->relPath, node->directoryFile, renamed, iconed)) {
        // A group without a file has one now: the next edit changes it (K9).
        node->directoryFile = *named;
    } else {
        return false;
    }
    m_store->noteChange(
        renamed && iconed
            ? i18ndc("dev.xarbit.appgrid", "@info %1 and %2 a category's names", "Renamed “%1” to “%2” and changed its icon", node->name, *renamed)
            : renamed ? i18ndc("dev.xarbit.appgrid", "@info %1 and %2 a category's names", "Renamed “%1” to “%2”", node->name, *renamed)
                      : i18ndc("dev.xarbit.appgrid", "@info %1 a category", "Changed the icon of “%1”", node->name));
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
        out.append(QVariantMap{{QStringLiteral("id"), state.id},
                               {QStringLiteral("when"), state.when.toLocalTime()},
                               {QStringLiteral("first"), state.first},
                               {QStringLiteral("changes"), state.changes},
                               {QStringLiteral("current"), current.contains(state.id)}});
    }
    return out;
}

bool MenuTreeModel::restoreState(const QString &id)
{
    const auto states = m_store ? m_store->savedStates() : QList<MenuStore::SavedState>();
    const auto state = std::find_if(states.cbegin(), states.cend(), [&](const MenuStore::SavedState &s) {
        return s.id == id;
    });
    if (state == states.cend() || !m_store->restoreState(id)) {
        return false;
    }
    m_store->noteChange(i18nd("dev.xarbit.appgrid", "Restored the menu of %1", QLocale().toString(state->when.toLocalTime(), QLocale::ShortFormat)));
    return true;
}

namespace
{
// A group's apps @p current in the order @p wanted gives (those it does
// not list after them, as they were).
QStringList orderedApps(const QStringList &current, const QStringList &wanted)
{
    QStringList apps;
    for (const QString &id : wanted) {
        if (current.contains(id) && !apps.contains(id)) {
            apps << id;
        }
    }
    for (const QString &id : current) {
        if (!apps.contains(id)) {
            apps << id;
        }
    }
    return apps;
}

// The <Layout> order of @p node with @p apps: its groups as they are, then
// the apps.
QStringList layoutOrder(const MenuTree::Node &node, const QStringList &apps)
{
    QStringList order;
    for (const MenuTree::Node &folder : node.folders) {
        order << folder.relPath.section(QLatin1Char('/'), -2, -2) + QLatin1Char('/');
    }
    return order << apps;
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
        },
        groupNote(at,
                  ki18ndc("dev.xarbit.appgrid", "@info %1 a category", "Reordered “%1”"),
                  ki18ndc("dev.xarbit.appgrid", "@info", "Reordered the top level")));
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
    const QString note = copy ? addedNote(storageIds, target) : movedNote(storageIds, source, target);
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
        },
        note);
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
    // The parent's apps after its groups, as they are: KDE's own order of
    // the two kinds (a layout of the system's own may have mixed them).
    QStringList order;
    for (const QString &folder : std::as_const(placed)) {
        order << folder.section(QLatin1Char('/'), -2, -2) + QLatin1Char('/');
    }
    for (const MenuTree::AppLeaf &app : node->apps) {
        order << app.storageId;
    }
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
        },
        groupNote(parent,
                  ki18ndc("dev.xarbit.appgrid", "@info %1 a category, %2 the one it is in", "Moved the category “%1” within “%2”").subs(groupName(at)),
                  ki18ndc("dev.xarbit.appgrid", "@info %1 a category", "Moved the category “%1” within the top level").subs(groupName(at))));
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
    m_store->noteChange(
        groupNote(target,
                  ki18ndc("dev.xarbit.appgrid", "@info %1 a category, %2 the one it went into", "Moved the category “%1” into “%2”").subs(groupName(from)),
                  ki18ndc("dev.xarbit.appgrid", "@info %1 a category", "Moved the category “%1” to the top level").subs(groupName(from))));
    std::optional<MenuTree::Node> group = MenuTree::takeFolder(m_root, from);
    if (group) {
        group->relPath = newPath;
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
        },
        i18ndc("dev.xarbit.appgrid", "@info %1 a category", "Deleted the category “%1”", groupName(at)));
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
    m_store->noteChange(i18ndc("dev.xarbit.appgrid", "@info %1 a category", "Restored the category “%1” to its default", groupName(node->relPath)));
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
        [](MenuTree::Node &) { },
        groupNote(at,
                  ki18ndc("dev.xarbit.appgrid", "@info %1 a category", "Sorted “%1” A–Z"),
                  ki18ndc("dev.xarbit.appgrid", "@info", "Sorted the top level A–Z")));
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
    // not show keeps its place in every other launcher (review 2026-12-20,
    // K7 - it went first there).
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
    // Let go where it began: nothing to write (K4 - a fixed <Layout> put
    // the apps installed later first).
    if (folders == allFolders && apps == allApps) {
        rebuildRows();
        return;
    }
    QStringList order;
    for (const QString &folder : folders) {
        order << folder.section(QLatin1Char('/'), -2, -2) + QLatin1Char('/');
    }
    order << apps;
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
        },
        groupNote(at,
                  ki18ndc("dev.xarbit.appgrid", "@info %1 a category", "Reordered “%1”"),
                  ki18ndc("dev.xarbit.appgrid", "@info", "Reordered the top level")));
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
