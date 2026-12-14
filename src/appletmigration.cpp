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
namespace
{
// The 1.9 "storageId=count" list (the one parser of the format: review
// 2026-12-13, C8-GLM).
QHash<QString, int> parseCounts(const KConfigGroup &general)
{
    return KeyValueList::fromList<QHash<QString, int>>(general.readEntry(AppGridFiles::legacyLaunchCountsKey(), QStringList()), [](const QString &value) {
        const int n = value.toInt();
        return n > 0 ? std::optional<int>(n) : std::nullopt;
    });
}
}

void copySettingsToStandalone(const KConfigGroup &appletGeneral, KConfig &appgridrc, KConfig &state, const QList<KConfigGroup> &otherApplets)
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
        {AppGridFiles::hiddenAppsKey(), &general},
        {AppGridFiles::recentAppsKey(), &stateGeneral},
    };
    // The launch counts, a "storageId=count" list in 1.9: one entry per app
    // in the state file's [LaunchCounts].
    const QString countsKey = AppGridFiles::legacyLaunchCountsKey();
    // Every widget counted its own launches, and the 2.0 daemon may have
    // counted some since the upgrade: they all add up. The migration runs
    // once (the marker above), so nothing is added twice. Only into an empty
    // group, as before, the 1.9 counts were lost once the daemon had counted
    // one launch (review 2026-12-14 second round, C1-MI).
    KConfigGroup counts = state.group(AppGridFiles::launchCountsGroup());
    QHash<QString, int> parsed = parseCounts(appletGeneral);
    for (const KConfigGroup &other : otherApplets) {
        const QHash<QString, int> theirs = parseCounts(other);
        for (auto it = theirs.cbegin(); it != theirs.cend(); ++it) {
            parsed[it.key()] += it.value();
        }
    }
    for (auto it = parsed.cbegin(); it != parsed.cend(); ++it) {
        counts.writeEntry(it.key(), counts.readEntry(it.key(), 0) + it.value(), flags);
    }
    // The hidden apps and the recents of every widget, this one's first: the
    // first widget to migrate used to win, and the other's hidden apps came
    // back, its recents went (review 2026-12-14, C2-GLM).
    const auto merged = [&appletGeneral, &otherApplets](const QString &key) {
        QStringList list = appletGeneral.readEntry(key, QStringList());
        for (const KConfigGroup &other : otherApplets) {
            for (const QString &id : other.readEntry(key, QStringList())) {
                if (!list.contains(id)) {
                    list.append(id);
                }
            }
        }
        return list;
    };
    for (auto it = launchState.cbegin(); it != launchState.cend(); ++it) {
        const QStringList list = merged(it.key());
        if (!list.isEmpty() && it.value()->readEntry(it.key(), QStringList()).isEmpty()) {
            it.value()->writeEntry(it.key(), list, flags);
        }
    }
    const auto entries = appletGeneral.entryMap();
    // The panel button stays the widget's own (review 2026-12-13, C4-GLM).
    const QStringList buttonKeys = AppGridFiles::buttonKeys();
    for (auto it = entries.cbegin(); it != entries.cend(); ++it) {
        if (it.key() == countsKey || buttonKeys.contains(it.key())) {
            continue;
        }
        if (launchState.contains(it.key())) {
            continue; // merged above
        }
        // Same schema, same keys: a setting copies over as it is - unless the
        // daemon, run before the applet, already holds one the user set there
        // (review 2026-12-13, C9-DS). entryMap() gives the entry's text, list
        // escapes included; written as text it reads back as the same list
        // (test_appletmigration).
        if (!general.hasKey(it.key())) {
            general.writeEntry(it.key(), it.value(), flags);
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
