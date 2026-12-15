/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "categorylayout.h"

#include <QHash>

namespace CategoryLayout
{
namespace
{
QList<Item> appItems(const QList<int> &apps)
{
    QList<Item> items;
    items.reserve(apps.size());
    for (const int app : apps) {
        items.append(Item{app, {}, {}});
    }
    return items;
}

// One category's apps: its own (no subfolder of it), and each subfolder's
// in the order first met, every list in the apps' order.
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

QList<Section> sections(const QList<App> &apps, const QStringList &order, const QList<MenuTree::RawFolder> &folders, Subfolders mode)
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
        Section section{category, {}};
        if (mode == Subfolders::Flat) {
            QList<int> all;
            for (int index = 0; index < apps.size(); ++index) {
                if (apps.at(index).categories.contains(category)) {
                    all.append(index);
                }
            }
            if (!all.isEmpty()) {
                section.groups.append(Group{QString(), appItems(all)});
            }
        } else {
            const Placement placement = place(apps, category);
            const QStringList subfolders = inMenuOrder(placement.subfolders, folders);
            if (mode == Subfolders::Titled) {
                if (!placement.own.isEmpty()) {
                    section.groups.append(Group{QString(), appItems(placement.own)});
                }
                for (const QString &subfolder : subfolders) {
                    section.groups.append(Group{subfolder, appItems(placement.bySubfolder.value(subfolder))});
                }
            } else {
                QList<Item> items = appItems(placement.own);
                for (const QString &subfolder : subfolders) {
                    items.append(Item{-1, subfolder, placement.bySubfolder.value(subfolder)});
                }
                if (!items.isEmpty()) {
                    section.groups.append(Group{QString(), items});
                }
            }
        }
        if (!section.groups.isEmpty()) {
            out.append(section);
        }
    }
    return out;
}
}
