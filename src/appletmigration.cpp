/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "appletmigration.h"
#include "configsync.h"

#include "appgridfiles.h"
#include "configcleanup.h"
#include "keyvaluelist.h"
#include "launchstatestore.h"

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
    const QString hiddenKey = AppGridFiles::hiddenAppsKey();
    const QString recentKey = AppGridFiles::recentAppsKey();
    const QString countsKey = AppGridFiles::legacyLaunchCountsKey();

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
    // The 2.0 daemon may have run first and recorded a launch or a hide: the
    // 1.9 list joins what is there, after it. Seeded only into an empty list,
    // the 1.9 hidden apps came back and the recents went (review 2026-12-15,
    // C1-OP, C2-SO).
    const auto join = [](QStringList list, const QStringList &more) {
        for (const QString &id : more) {
            if (!list.contains(id)) {
                list.append(id);
            }
        }
        return list;
    };

    // appgridrc first: the settings, the hidden apps and the marker, saved
    // together. The counts below are added, not set, so they must follow a
    // saved marker: with appgridrc unwritable (a read-only or full ~/.config)
    // every start added the 1.9 counts again (review 2026-12-15, C8-OP).
    const QStringList hidden = join(general.readEntry(hiddenKey, QStringList()), merged(hiddenKey));
    if (!hidden.isEmpty()) {
        general.writeEntry(hiddenKey, hidden, flags);
    }
    const auto entries = appletGeneral.entryMap();
    // The panel button stays the widget's own (review 2026-12-13, C4-GLM).
    const QStringList buttonKeys = AppGridFiles::buttonKeys();
    for (auto it = entries.cbegin(); it != entries.cend(); ++it) {
        if (it.key() == countsKey || it.key() == hiddenKey || it.key() == recentKey || buttonKeys.contains(it.key())) {
            continue;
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
    if (!ConfigSync::now(appgridrc)) {
        return;
    }

    // The state: the recents and the launch counts. Every widget counted its
    // own launches, and the 2.0 daemon may have counted some since the
    // upgrade: they all add up (review 2026-12-14 second round, C1-MI). The
    // marker, saved above, keeps it to once.
    QStringList recent = join(stateGeneral.readEntry(recentKey, QStringList()), merged(recentKey));
    if (!recent.isEmpty()) {
        recent = recent.mid(0, LaunchStateStore::RecentHistoryLength);
        stateGeneral.writeEntry(recentKey, recent, flags);
    }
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
    ConfigSync::now(state);
}
}
