/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "menu/menuscanner.h"
#include "common/iconname.h"

#include "apps/installsource.h"
#include "apps/searchterms.h"

#include <KLocalizedString>
#include <KServiceGroup>

#include <QFileInfo>
#include <QString>

#include <functional>

namespace MenuScanner
{

QString rootCategoryLabel()
{
    // Translated - not a hard-coded English word (review 2026-12-13,
    // A10-DS); the msgid the built-in categories had, so it keeps its
    // translations.
    return i18n("Other");
}

QString categoryOf(const QString &relPath)
{
    const QString top = relPath.section(QLatin1Char('/'), 0, 0);
    return top.isEmpty() ? rootCategoryKey() : top;
}

QString categoryAfterMove(const QString &category, const QString &from, const QString &to)
{
    // Only a top-level group is a category; one inside it moving leaves it.
    const bool topLevel = from.count(QLatin1Char('/')) == 1 && from.endsWith(QLatin1Char('/'));
    return topLevel && categoryOf(from) == category && !to.isEmpty() ? categoryOf(to) : category;
}

std::optional<AppEntry> entryFor(const KService::Ptr &service, const QString &relPath)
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
    appEntry.desktopCategories = service->categories();
    appEntry.searchTerms =
        SearchTerms::untranslated(appEntry.desktopFile, QStringList{appEntry.name, appEntry.genericName} + appEntry.keywords, &appEntry.untranslatedName);
    appEntry.kindTerms = SearchTerms::kindWords(appEntry.desktopCategories);
    appEntry.native = SearchTerms::isNative(appEntry.desktopCategories);
    appEntry.installSource = InstallSource::of(service);
    appEntry.folders = {relPath};
    appEntry.categories.append(categoryOf(relPath));
    return appEntry;
}

void shareRootCategory(RawScan &raw)
{
    for (const MenuTree::RawFolder &folder : std::as_const(raw.folders)) {
        const QString key = categoryOf(folder.relPath);
        if (folder.relPath != key + QLatin1Char('/') || folder.name != rootCategoryLabel()) {
            continue;
        }
        for (AppEntry &app : raw.occurrences) {
            if (app.folders.value(0).isEmpty()) {
                app.categories = {key};
            }
        }
        return;
    }
}

RawScan scan()
{
    RawScan out;

    // Recurse the XDG menu; relPath is the current folder's menu path, the
    // folder an app sits in (its first segment the app's category).
    std::function<void(const KServiceGroup::Ptr &, const QString &)> walk;
    walk = [&](const KServiceGroup::Ptr &group, const QString &relPath) {
        if (!group || !group->isValid()) {
            return;
        }
        // sorted = the menu's own order: KServiceGroup applies its <Layout>
        // (what kmenuedit writes), alphabetical only where none is given -
        // by the name the grid shows, not the GenericName (#223). Unsorted
        // would be the order the .menu files define the groups in.
        const auto entries = group->entries(true /* sorted */, true /* excludeNoDisplay */, false /* allowSeparators */, false /* sortByGenericName */);
        // Each group's place among what this group lists, apps included.
        int position = 0;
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
                // Absolute or relative to the apps resource: the name is the key.
                // A group without one gets "<path>/.directory", a file that
                // is no one's.
                const QString directory = QFileInfo(subGroup->directoryEntryPath()).fileName();
                folder.directoryFile = directory == QLatin1String(".directory") ? QString() : directory;
                folder.position = position++;
                out.folders.append(folder);

                walk(subGroup, subGroup->relPath());
                continue;
            }

            if (!entry->isType(KST_KService)) {
                continue;
            }
            if (auto appEntry = entryFor(KService::Ptr(static_cast<KService *>(entry.data())), relPath)) {
                out.occurrences.append(*appEntry);
                ++position;
            }
        }
    };

    walk(KServiceGroup::root(), QString());
    shareRootCategory(out);
    return out;
}

} // namespace MenuScanner
