/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "state/configcleanup.h"
#include "state/configsync.h"

#include <KConfigGroup>

#include <QStringList>

namespace ConfigCleanup
{
void pruneObsoleteKeys(KConfigGroup &group)
{
    static const QStringList obsolete = {
        QStringLiteral("favoritesPortedToKAstats"),
        QStringLiteral("headerActionsMigrated"),
        QStringLiteral("iconMigratedFrom17"),
        QStringLiteral("powerButtonsMigrated"),
        QStringLiteral("powerButtonsHidden"),
        QStringLiteral("powerButtonOrder"),
        QStringLiteral("showSessionButtons"),
        QStringLiteral("favoriteApps"),
        QStringLiteral("backgroundOpacity"),
        QStringLiteral("cornerRadius"),
        QStringLiteral("enableBackgroundContrast"),
        QStringLiteral("enableBlur"),
        QStringLiteral("openAnimation"),
        QStringLiteral("useThemeBackground"),
        QStringLiteral("dimBackground"),
        QStringLiteral("overrideRadius"),
        // Old new-app seen-set: replaced by NewAppsTracker's baseline in its own
        // appgridstaterc (installed-apps list + per-app FirstSeen), so this is dead.
        QStringLiteral("knownApps"),
        // AppGrid's own categories went: the KDE menu's are the only ones
        // (owner's decision, 2026-12-15).
        QStringLiteral("useSystemCategories"),
        // Off, a search kept to the open tab, and an app that was installed
        // was not found: it covers all of them (owner, 2026-12-21).
        QStringLiteral("searchAll"),
        // 2.0 development builds' category switches, before "Show apps"
        // (categoryView) replaced them; never in a release (review
        // 2026-12-15, C7-OP).
        QStringLiteral("groupByCategory"),
        QStringLiteral("categoryFoldersEnabled"),
    };
    bool removed = false;
    // "Open on the screen with mouse focus" (a bool) became the screen to open
    // on (#236): true was the active screen (0, the default), false the
    // panel's (1).
    const QString oldScreenKey = QStringLiteral("openOnActiveScreen");
    if (group.hasKey(oldScreenKey)) {
        const QString newScreenKey = QStringLiteral("openOnScreen");
        if (!group.hasKey(newScreenKey) && !group.readEntry(oldScreenKey, true)) {
            group.writeEntry(newScreenKey, 1);
        }
        group.deleteEntry(oldScreenKey);
        removed = true;
    }
    // "Start with favorites tab" (a bool) became the start tab (#222): true
    // was the favourites (1); false, All, is the default and needs no entry.
    const QString oldStartKey = QStringLiteral("startWithFavorites");
    if (group.hasKey(oldStartKey)) {
        const QString newStartKey = QStringLiteral("startTab");
        if (!group.hasKey(newStartKey) && group.readEntry(oldStartKey, false)) {
            group.writeEntry(newStartKey, 1);
        }
        group.deleteEntry(oldStartKey);
        removed = true;
    }
    for (const QString &key : obsolete) {
        if (group.hasKey(key)) {
            group.deleteEntry(key);
            removed = true;
        }
    }
    // No Notify needed: another process follows the settings by watching the
    // file (SharedSettings::follow), which this sync rewrites (review
    // 2026-12-14 second round, C2-GLM).
    if (removed) {
        ConfigSync::now(group);
    }
}
}
