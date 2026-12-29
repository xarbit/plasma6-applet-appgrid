/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "state/appletmigration.h"

#include "state/configsync.h"

#include "common/appgridconstants.h"
#include "common/appgridfiles.h"
#include "state/configcleanup.h"

#include <KConfig>
#include <KConfigGroup>

#include <algorithm>

namespace AppletMigration
{
namespace
{
// The widgets in the order their settings count (appletmigration.h).
QList<KConfigGroup> bySettingsOrder(const QList<Widget> &input)
{
    const auto rank = [](const Widget &widget) {
        if (widget.pluginId == AppGrid::ApplicationId) {
            return 0; // 1.9's launcher widget, being replaced
        }
        return widget.pluginId.endsWith(QLatin1String(".panel")) ? 2 : 1;
    };
    QList<Widget> widgets = input;
    std::stable_sort(widgets.begin(), widgets.end(), [&rank](const Widget &a, const Widget &b) {
        return rank(a) != rank(b) ? rank(a) < rank(b) : (a.own && !b.own);
    });
    QList<KConfigGroup> out;
    for (const Widget &widget : std::as_const(widgets)) {
        out.append(widget.general);
    }
    return out;
}
}

void copySettingsToStandalone(const QList<Widget> &input, KConfig &appgridrc)
{
    const QList<KConfigGroup> widgets = bySettingsOrder(input);
    KConfigGroup marker = appgridrc.group(QStringLiteral("Migration"));
    if (marker.readEntry("fromPlasmoid", false)) {
        return; // already migrated - the daemon owns appgridrc now
    }
    constexpr auto flags = KConfigBase::Persistent | KConfigBase::Notify;
    KConfigGroup general = appgridrc.group(QStringLiteral("General"));
    const QString hiddenKey = AppGridFiles::hiddenAppsKey();
    const QString recentKey = AppGridFiles::recentAppsKey();
    const QString countsKey = AppGridFiles::legacyLaunchCountsKey();

    // The hidden apps of every widget, in their order: the first widget to
    // migrate used to win, and the other's hidden apps came back.
    const auto merged = [&widgets](const QString &key) {
        QStringList list;
        for (const KConfigGroup &widget : widgets) {
            for (const QString &id : widget.readEntry(key, QStringList())) {
                if (!list.contains(id)) {
                    list.append(id);
                }
            }
        }
        return list;
    };
    // The 2.0 daemon may have run first and recorded a hide: the 1.9 list
    // joins what is there, after it. Seeded only into an empty list, the 1.9
    // hidden apps came back.
    const auto join = [](QStringList list, const QStringList &more) {
        for (const QString &id : more) {
            if (!list.contains(id)) {
                list.append(id);
            }
        }
        return list;
    };

    // 1.7 kept the favourites in the widget (favoriteApps); 1.8 and 1.9 put
    // them in KActivities on their first start and said so
    // (favoritesPortedToKAstats). A widget that never ran those: its list,
    // the widgets in their order, each once, handed to FavoritesFeature
    // (LaunchStateStore::legacyFavorites) - the cleanup below takes the key
    // away (owner, 2026-12-23: from 1.7 the favourites were lost).
    // One widget ported them already: KActivities has the user's list, and a
    // widget 1.8 never opened (a second one) would bring back favourites
    // removed since - none then.
    QStringList favorites;
    const bool ported = std::any_of(widgets.cbegin(), widgets.cend(), [](const KConfigGroup &widget) {
        return widget.readEntry(AppGridFiles::oldFavoritesPortedKey(), false);
    });
    for (const KConfigGroup &widget : ported ? QList<KConfigGroup>() : widgets) {
        for (const QString &id : widget.readEntry(AppGridFiles::oldFavoritesKey(), QStringList())) {
            if (!id.isEmpty() && !favorites.contains(id)) {
                favorites.append(id);
            }
        }
    }
    if (!favorites.isEmpty()) {
        marker.writeEntry(AppGridFiles::legacyFavoritesKey(), favorites, flags);
    }
    // And said so in each widget, as 1.8 and 1.9 did: the list stays in the
    // widget's config (nothing ever took it away), and a migration run
    // again - appgridrc removed to start afresh - must not bring back the
    // favourites removed since. Written on the widget's completion, not in
    // its constructor (see AppGridPlugin::migrateConfigToStandalone).
    for (const KConfigGroup &widget : widgets) {
        if (widget.hasKey(AppGridFiles::oldFavoritesKey()) && !widget.readEntry(AppGridFiles::oldFavoritesPortedKey(), false)) {
            KConfigGroup(widget).writeEntry(AppGridFiles::oldFavoritesPortedKey(), true);
        }
    }

    // The settings, the hidden apps and the marker, saved together.
    const QStringList hidden = join(general.readEntry(hiddenKey, QStringList()), merged(hiddenKey));
    if (!hidden.isEmpty()) {
        general.writeEntry(hiddenKey, hidden, flags);
    }
    // The panel button stays the widget's own.
    const QStringList buttonKeys = AppGridFiles::buttonKeys();
    const auto isSetting = [&](const QString &key) {
        return key != countsKey && key != hiddenKey && key != recentKey && !buttonKeys.contains(key);
    };
    // The settings are the first widget's that has any: the 2.0 update script
    // puts the launcher widget in place of the 1.9 one (its plugin id
    // changed), and the new widget may run this before the script copied the
    // old one's settings over.
    const auto hasSettings = [&isSetting](const KConfigGroup &group) {
        const QStringList keys = group.keyList();
        return std::any_of(keys.cbegin(), keys.cend(), isSetting);
    };
    const auto first = std::find_if(widgets.cbegin(), widgets.cend(), hasSettings);
    const auto entries = first != widgets.cend() ? first->entryMap() : QMap<QString, QString>();
    for (auto it = entries.cbegin(); it != entries.cend(); ++it) {
        if (!isSetting(it.key())) {
            continue;
        }
        // Same schema, same keys: a setting copies over as it is - unless the
        // daemon, run before the applet, already holds one the user set
        // there. entryMap() gives the entry's text, list escapes included;
        // written as text it reads back as the same list
        // (test_appletmigration).
        if (!general.hasKey(it.key())) {
            general.writeEntry(it.key(), it.value(), flags);
        }
    }
    // The keys 1.9 still had and 2.0 no longer reads came along with the
    // rest; the launcher's own tidy ran before this, so tidy here. And in
    // the widgets, read for the last time above: they kept them too.
    ConfigCleanup::pruneObsoleteKeys(general);
    for (const KConfigGroup &widget : widgets) {
        KConfigGroup group(widget);
        ConfigCleanup::pruneMigratedWidget(group);
    }
    marker.writeEntry("fromPlasmoid", true);
    ConfigSync::now(appgridrc);
}
}
