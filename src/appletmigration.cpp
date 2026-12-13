/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "appletmigration.h"

#include "configcleanup.h"

#include <KConfig>
#include <KConfigGroup>
#include <QHash>

namespace AppletMigration
{
void copySettingsToStandalone(const KConfigGroup &appletGeneral, KConfig &appgridrc, KConfig &state)
{
    KConfigGroup marker = appgridrc.group(QStringLiteral("Migration"));
    if (marker.readEntry("fromPlasmoid", false)) {
        return; // already migrated - the daemon owns appgridrc now
    }
    constexpr auto flags = KConfigBase::Persistent | KConfigBase::Notify;
    KConfigGroup general = appgridrc.group(QStringLiteral("General"));
    KConfigGroup stateGeneral = state.group(QStringLiteral("General"));
    // 1.9's launch state: the hidden apps are configuration, the recents and
    // launch counts state. Each seeds only a list not there yet (the daemon
    // may have run first and recorded a launch).
    const QHash<QString, KConfigGroup *> launchState{
        {QStringLiteral("hiddenApps"), &general},
        {QStringLiteral("recentApps"), &stateGeneral},
        {QStringLiteral("launchCounts"), &stateGeneral},
    };
    const auto entries = appletGeneral.entryMap();
    for (auto it = entries.cbegin(); it != entries.cend(); ++it) {
        KConfigGroup *into = launchState.value(it.key(), nullptr);
        if (!into) {
            // Same schema, same keys: a setting copies over as it is.
            general.writeEntry(it.key(), it.value(), flags);
        } else if (into->readEntry(it.key(), QStringList()).isEmpty()) {
            into->writeEntry(it.key(), it.value(), flags);
        }
    }
    // The keys 1.9 still had and 2.0 no longer reads came along with the
    // rest; the launcher's own tidy ran before this, so tidy here.
    ConfigCleanup::pruneObsoleteKeys(general);
    marker.writeEntry("fromPlasmoid", true);
    state.sync();
    appgridrc.sync();
}
}
