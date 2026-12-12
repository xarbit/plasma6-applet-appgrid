/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "appletmigration.h"

#include "launchstatestore.h"

#include <KConfig>
#include <KConfigGroup>

namespace AppletMigration
{
void copySettingsToStandalone(const KConfigGroup &appletGeneral, KConfig &appgridrc)
{
    KConfigGroup marker = appgridrc.group(QStringLiteral("Migration"));
    if (marker.readEntry("fromPlasmoid", false)) {
        return; // already migrated — the daemon owns appgridrc now
    }
    // Same schema, same keys: the applet's settings copy over as they are.
    // Its [General] still holds 1.9's launch state too, and appgridrc's
    // [General] is also the shared LaunchStateStore: those keys only seed
    // what the store lacks, the rule of LaunchStateStore::migrateFrom(), so a
    // hide or launch recorded since is never overwritten.
    static const QStringList launchStateKeys = {QStringLiteral("hiddenApps"), QStringLiteral("recentApps"), QStringLiteral("launchCounts")};
    KConfigGroup general = appgridrc.group(QStringLiteral("General"));
    const auto entries = appletGeneral.entryMap();
    for (auto it = entries.cbegin(); it != entries.cend(); ++it) {
        if (launchStateKeys.contains(it.key()) && !general.readEntry(it.key(), QStringList()).isEmpty()) {
            continue;
        }
        general.writeEntry(it.key(), it.value());
    }
    marker.writeEntry("fromPlasmoid", true);
    appgridrc.sync();
}

void moveLaunchState(const KConfigGroup &appletGeneral, LaunchStateStore &store)
{
    // The same keys, even though the applet's schema no longer maps them.
    store.migrateFrom(appletGeneral.readEntry("hiddenApps", QStringList()),
                      appletGeneral.readEntry("recentApps", QStringList()),
                      appletGeneral.readEntry("launchCounts", QStringList()));
}
}
