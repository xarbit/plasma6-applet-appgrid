/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "menuscanner.h"
#include "iconname.h"

#include "categorymapping.h"
#include "installsource.h"

#include <KServiceGroup>

#include <QString>

#include <functional>

namespace MenuScanner
{

std::optional<AppEntry> entryFor(const KService::Ptr &service, bool systemMode, const QString &topCategory, const QString &relPath)
{
    if (!service || !service->isApplication() || service->noDisplay()) {
        return std::nullopt;
    }
    // Exec is optional for a D-Bus activatable entry (Desktop Entry Spec); the
    // launcher (KIO::ApplicationLauncherJob) activates it over D-Bus.
    if (service->exec().isEmpty() && !service->property<bool>(QStringLiteral("DBusActivatable"))) {
        return std::nullopt;
    }
    const QString storageId = service->storageId();
    if (storageId.isEmpty()) {
        return std::nullopt;
    }

    AppEntry appEntry;
    appEntry.name = service->name();
    appEntry.icon = IconName::safe(service->icon());
    appEntry.desktopFile = service->entryPath();
    appEntry.genericName = service->genericName();
    appEntry.storageId = storageId;
    appEntry.keywords = service->keywords();
    appEntry.comment = service->comment();
    appEntry.installSource = InstallSource::of(service);
    appEntry.folderRelPath = relPath;
    if (systemMode) {
        // An app at the menu's root: the "Other" bucket, translated as in
        // AppGrid's own categories - not a hard-coded English word (review
        // 2026-12-13, A10-DS).
        appEntry.categories.append(topCategory.isEmpty() ? bucketLabel(QStringLiteral("Other")) : topCategory);
    } else {
        appEntry.categories = AppModel::mapCategories(service->categories());
    }
    return appEntry;
}

RawScan scan(bool systemMode)
{
    RawScan out;

    // Recurse the XDG menu. Two contexts thread down the tree:
    //   topCategory — the first-level group's caption, the system-mode category
    //                 every descendant app inherits (set once, never overwritten).
    //   relPath     — the current folder's menu path, the folder an app sits in.
    std::function<void(const KServiceGroup::Ptr &, const QString &, const QString &)> walk;
    walk = [&](const KServiceGroup::Ptr &group, const QString &topCategory, const QString &relPath) {
        if (!group || !group->isValid()) {
            return;
        }
        // sorted = the menu's own order: KServiceGroup applies its <Layout>
        // (what kmenuedit writes), alphabetical only where none is given -
        // by the name the grid shows, not the GenericName (#223). Unsorted
        // would be the order the .menu files define the groups in.
        const auto entries = group->entries(true /* sorted */, true /* excludeNoDisplay */, false /* allowSeparators */, false /* sortByGenericName */);
        for (const auto &entry : entries) {
            if (entry->isType(KST_KServiceGroup)) {
                const auto subGroup = KServiceGroup::Ptr(static_cast<KServiceGroup *>(entry.data()));
                if (!subGroup || !subGroup->isValid() || subGroup->noDisplay()) {
                    continue;
                }
                const QString caption = subGroup->caption().isEmpty() ? subGroup->name() : subGroup->caption();

                // Emit the folder for the tree (every level).
                MenuTree::RawFolder folder;
                folder.relPath = subGroup->relPath();
                folder.name = caption;
                folder.icon = IconName::safe(subGroup->icon());
                out.folders.append(folder);

                // The top-level caption is the category descendants inherit; once
                // set (we're below the root) it sticks for the whole subtree.
                const QString childTop = topCategory.isEmpty() ? caption : topCategory;
                walk(subGroup, childTop, subGroup->relPath());
                continue;
            }

            if (!entry->isType(KST_KService)) {
                continue;
            }
            if (auto appEntry = entryFor(KService::Ptr(static_cast<KService *>(entry.data())), systemMode, topCategory, relPath)) {
                out.occurrences.append(*appEntry);
            }
        }
    };

    walk(KServiceGroup::root(), QString(), QString());
    return out;
}

} // namespace MenuScanner
