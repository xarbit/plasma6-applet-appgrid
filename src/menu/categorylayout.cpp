/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "menu/categorylayout.h"

#include <QHash>

#include <algorithm>
#include <limits>

namespace CategoryLayout
{
namespace
{
// A category's apps: its own (no subfolder of it), and each subfolder's in
// the order first met.
struct Placement {
    QList<int> own;
    QStringList subfolders;
    QHash<QString, QList<int>> bySubfolder;
};

Placement place(const QList<App> &apps, const QString &category)
{
    Placement placement;
    const QString prefix = category + QLatin1Char('/');
    for (int index = 0; index < apps.size(); ++index) {
        const App &app = apps.at(index);
        if (!app.categories.contains(category)) {
            continue;
        }
        bool own = false;
        QStringList subfolders;
        for (const QString &folder : app.folders) {
            if (!folder.startsWith(prefix)) {
                continue;
            }
            const QString subfolder = subfolderOf(folder, category);
            if (subfolder.isEmpty()) {
                own = true;
            } else if (!subfolders.contains(subfolder)) {
                subfolders.append(subfolder);
            }
        }
        // In none of the category's folders: the root apps joined to it
        // (MenuScanner::shareRootCategory), or a source without folders.
        if (own || subfolders.isEmpty()) {
            placement.own.append(index);
        }
        for (const QString &subfolder : std::as_const(subfolders)) {
            if (!placement.bySubfolder.contains(subfolder)) {
                placement.subfolders.append(subfolder);
            }
            placement.bySubfolder[subfolder].append(index);
        }
    }
    return placement;
}

// The subfolders in the menu's order; one the menu list lacks after, as met.
QStringList inMenuOrder(const QStringList &subfolders, const QList<MenuTree::RawFolder> &folders)
{
    QStringList ordered;
    for (const MenuTree::RawFolder &folder : folders) {
        if (subfolders.contains(folder.relPath) && !ordered.contains(folder.relPath)) {
            ordered.append(folder.relPath);
        }
    }
    for (const QString &subfolder : subfolders) {
        if (!ordered.contains(subfolder)) {
            ordered.append(subfolder);
        }
    }
    return ordered;
}

// A group's apps in the menu editor's order - each by its place in the
// group's folders (@p inGroup), so an app in two folders takes its place in
// each (review 2026-12-15, A1-SO); one in none of them (the root apps
// joined to the category) by its first place. One the menu does not place
// comes after, as it came (the sort is stable).
template<typename InGroup>
QList<int> byMenuPosition(QList<int> apps, const QList<App> &all, InGroup inGroup)
{
    const auto rank = [&all, &inGroup](int app) {
        const App &entry = all.at(app);
        int inThisGroup = std::numeric_limits<int>::max();
        int first = std::numeric_limits<int>::max();
        for (qsizetype i = 0; i < entry.menuPositions.size(); ++i) {
            const int position = entry.menuPositions.at(i);
            if (position < 0) {
                continue;
            }
            first = std::min(first, position);
            if (inGroup(entry.folders.value(i))) {
                inThisGroup = std::min(inThisGroup, position);
            }
        }
        return inThisGroup != std::numeric_limits<int>::max() ? inThisGroup : first;
    };
    std::stable_sort(apps.begin(), apps.end(), [&rank](int l, int r) {
        return rank(l) < rank(r);
    });
    return apps;
}
}

QString subfolderOf(const QString &folder, const QString &category)
{
    const QString prefix = category + QLatin1Char('/');
    if (!folder.startsWith(prefix)) {
        return {};
    }
    const QString first = folder.mid(prefix.size()).section(QLatin1Char('/'), 0, 0);
    return first.isEmpty() ? QString() : prefix + first + QLatin1Char('/');
}

QList<Section> sections(const QList<App> &apps, const QStringList &order, const QList<MenuTree::RawFolder> &folders)
{
    QStringList categories = order;
    if (categories.isEmpty()) {
        for (const App &app : apps) {
            for (const QString &category : app.categories) {
                if (!categories.contains(category)) {
                    categories.append(category);
                }
            }
        }
    }

    QList<Section> out;
    for (const QString &category : std::as_const(categories)) {
        const Placement placement = place(apps, category);
        Section section{category, {}};
        if (!placement.own.isEmpty()) {
            const QString prefix = category + QLatin1Char('/');
            const auto own = [&prefix, &category](const QString &folder) {
                return folder.startsWith(prefix) && subfolderOf(folder, category).isEmpty();
            };
            section.groups.append(Group{QString(), byMenuPosition(placement.own, apps, own)});
        }
        for (const QString &subfolder : inMenuOrder(placement.subfolders, folders)) {
            const auto inSubfolder = [&subfolder, &category](const QString &folder) {
                return subfolderOf(folder, category) == subfolder;
            };
            section.groups.append(Group{subfolder, byMenuPosition(placement.bySubfolder.value(subfolder), apps, inSubfolder)});
        }
        if (!section.groups.isEmpty()) {
            out.append(section);
        }
    }
    return out;
}
}
