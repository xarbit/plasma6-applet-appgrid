/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "appletmigration.h"
#include "configsync.h"

#include "appgridfiles.h"
#include "configcleanup.h"
#include "keyvaluelist.h"

#include <KConfig>
#include <KConfigGroup>
#include <QHash>

#include <optional>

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
    };
    // The launch counts, a "storageId=count" list in 1.9: one entry per app
    // in the state file's [LaunchCounts].
    const QString countsKey = QStringLiteral("launchCounts");
    KConfigGroup counts = state.group(QStringLiteral("LaunchCounts"));
    if (counts.keyList().isEmpty()) {
        // The one parser of the format (review 2026-12-13, C8-GLM).
        const auto parsed = KeyValueList::fromList<QHash<QString, int>>(appletGeneral.readEntry(countsKey, QStringList()), [](const QString &value) {
            const int n = value.toInt();
            return n > 0 ? std::optional<int>(n) : std::nullopt;
        });
        for (auto it = parsed.cbegin(); it != parsed.cend(); ++it) {
            counts.writeEntry(it.key(), it.value(), flags);
        }
    }
    const auto entries = appletGeneral.entryMap();
    // The panel button stays the widget's own (review 2026-12-13, C4-GLM).
    const QStringList buttonKeys = AppGridFiles::buttonKeys();
    for (auto it = entries.cbegin(); it != entries.cend(); ++it) {
        if (it.key() == countsKey || buttonKeys.contains(it.key())) {
            continue;
        }
        KConfigGroup *into = launchState.value(it.key(), nullptr);
        if (!into) {
            // Same schema, same keys: a setting copies over as it is - unless
            // the daemon, run before the applet, already holds one the user
            // set there (review 2026-12-13, C9-DS). entryMap() gives the
            // entry's text, list escapes included; written as text it reads
            // back as the same list (test_appletmigration).
            if (!general.hasKey(it.key())) {
                general.writeEntry(it.key(), it.value(), flags);
            }
        } else if (into->readEntry(it.key(), QStringList()).isEmpty()) {
            into->writeEntry(it.key(), it.value(), flags);
        }
    }
    // The keys 1.9 still had and 2.0 no longer reads came along with the
    // rest; the launcher's own tidy ran before this, so tidy here.
    ConfigCleanup::pruneObsoleteKeys(general);
    marker.writeEntry("fromPlasmoid", true);
    ConfigSync::now(state);
    ConfigSync::now(appgridrc);
}
}
