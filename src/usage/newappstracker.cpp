/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "usage/newappstracker.h"
#include "common/appgridfiles.h"
#include "state/configsync.h"

#include "common/keyvaluelist.h"

#include <KConfigGroup>
#include <QFile>
#include <QStandardPaths>

#include <optional>
#include <utility>

namespace
{
// How many days an app counts as newly installed. Matches Kickoff's
// AppEntry::s_newlyInstalledDays.
constexpr int kNewAppDays = 3;

constexpr QLatin1String kGroup{"NewApps"};
constexpr QLatin1String kInstalledKey{"installedApps"};
// [NewApps][FirstSeen], one entry per app (<storageId>=yyyy-MM-dd). Before,
// a "storageId=date" list in one
// key of [NewApps] (review 2026-12-14, A3-DS).
constexpr QLatin1String kFirstSeenGroup{"FirstSeen"};
constexpr QLatin1String kLegacyFirstSeenKey{"firstSeen"};

// The state file, ~/.local/state/appgridstaterc.
KSharedConfig::Ptr openState()
{
    const QString name = AppGridFiles::state();
    KSharedConfig::Ptr state = KSharedConfig::openStateConfig(name);
    // Before 2.0 it was ~/.config/appgridstaterc: move the baseline over once,
    // so apps installed meanwhile still flag and nothing old does.
    const QString old = QStandardPaths::locate(QStandardPaths::GenericConfigLocation, name);
    if (!old.isEmpty()) {
        KConfigGroup to = state->group(kGroup);
        bool moved = to.hasKey(kInstalledKey);
        if (!moved) {
            const KConfig from(old, KConfig::SimpleConfig);
            const QMap<QString, QString> entries = from.group(kGroup).entryMap();
            for (auto it = entries.cbegin(); it != entries.cend(); ++it) {
                to.writeEntry(it.key(), it.value());
            }
            moved = ConfigSync::now(*state);
        }
        // Only once the state file holds the baseline: deleted before a
        // failed write, it was gone, and apps installed meanwhile never
        // flagged (review 2026-12-14 second round, Z4-DS).
        if (moved) {
            QFile::remove(old);
        }
    }
    return state;
}

// An app is "newly installed" while its first-seen date is valid and inside the
// window; the same predicate gates both the stored set and the badge set.
bool withinWindow(const QDate &firstSeen, const QDate &today)
{
    // A date in the future (written while the clock was ahead) is outside the
    // window, or it would stay "new" until that date passes.
    const qint64 age = firstSeen.isValid() ? firstSeen.daysTo(today) : -1;
    return age >= 0 && age < kNewAppDays;
}

// The dates as stored: the group, or - before it was written - the legacy
// list, converted by the next refresh.
QHash<QString, QDate> readFirstSeen(const KConfigGroup &group)
{
    const auto toDate = [](const QString &value) -> std::optional<QDate> {
        const QDate date = QDate::fromString(value, Qt::ISODate);
        return date.isValid() ? std::optional(date) : std::nullopt;
    };
    const KConfigGroup dates = group.group(kFirstSeenGroup);
    if (!dates.exists() && group.hasKey(kLegacyFirstSeenKey)) {
        return KeyValueList::fromList<QHash<QString, QDate>>(group.readEntry(kLegacyFirstSeenKey, QStringList()), toDate);
    }
    QHash<QString, QDate> map;
    const QMap<QString, QString> entries = dates.entryMap();
    for (auto it = entries.cbegin(); it != entries.cend(); ++it) {
        if (const auto date = toDate(it.value())) {
            map.insert(it.key(), *date);
        }
    }
    return map;
}
}

NewAppsTracker::NewAppsTracker(std::unique_ptr<UsedApps> usedApps, const KSharedConfig::Ptr &config, QObject *parent)
    : QObject(parent)
    , m_usedApps(std::move(usedApps))
    // The state file, shared with the launch state's recents; written without
    // Notify, so its syncs never wake the launch-state watchers.
    , m_config(config ? config : openState())
{
    m_firstSeen = readFirstSeen(m_config->group(kGroup));
    if (m_usedApps) {
        connect(m_usedApps.get(), &UsedApps::usedAppsChanged, this, &NewAppsTracker::recompute);
    }
    recompute();
}

NewAppsTracker::~NewAppsTracker() = default;

void NewAppsTracker::refresh(const QStringList &installedIds)
{
    // The app model loads asynchronously; an empty list means "not loaded yet",
    // never a real install state. Refreshing on it would wipe the baseline and
    // then reseed from the full list, so a genuinely new app would never flag.
    if (installedIds.isEmpty()) {
        return;
    }

    // From the file, not from memory: the daemon and a Panel widget each
    // keep a tracker on this file, and each wrote back the dates it read at
    // start - one erased the other's new apps (review 2026-12-14, A2-DS).
    m_config->reparseConfiguration();
    KConfigGroup group = m_config->group(kGroup);
    const QHash<QString, QDate> storedFirstSeen = readFirstSeen(group);
    const QStringList storedList = group.readEntry(kInstalledKey, QStringList());
    const QSet<QString> stored(storedList.cbegin(), storedList.cend());
    const QDate today = QDate::currentDate();

    QHash<QString, QDate> next;
    next.reserve(installedIds.size());
    for (const QString &id : installedIds) {
        QDate firstSeen;
        if (stored.isEmpty() || stored.contains(id)) {
            // Baseline seed (empty store) or an already-known app: keep its date,
            // but drop it once the window has lapsed so firstSeen stays small.
            firstSeen = storedFirstSeen.value(id);
            if (!withinWindow(firstSeen, today)) {
                firstSeen = QDate();
            }
        } else {
            // Absent from a non-empty baseline → genuinely newly installed.
            firstSeen = today;
        }
        if (firstSeen.isValid()) {
            next.insert(id, firstSeen);
        }
    }

    // A reinstall inside the window re-flags as new: there is no LastSeen grace
    // like Kickoff's. Rare and harmless; add the grace only if it bites.
    if (storedList != installedIds) {
        group.writeEntry(kInstalledKey, installedIds);
    }
    KConfigGroup dates = group.group(kFirstSeenGroup);
    const QStringList storedIds = dates.keyList();
    for (const QString &id : storedIds) {
        if (!next.contains(id)) {
            dates.deleteEntry(id);
        }
    }
    for (auto it = next.cbegin(); it != next.cend(); ++it) {
        const QString date = it.value().toString(Qt::ISODate);
        if (dates.readEntry(it.key(), QString()) != date) {
            dates.writeEntry(it.key(), date);
        }
    }
    if (group.hasKey(kLegacyFirstSeenKey)) {
        group.deleteEntry(kLegacyFirstSeenKey);
    }
    if (group.config()->isDirty()) {
        ConfigSync::now(group);
    }

    m_firstSeen = std::move(next);
    recompute();
}

void NewAppsTracker::forget()
{
    m_config->deleteGroup(kGroup);
    ConfigSync::now(*m_config);
    m_firstSeen.clear();
    recompute();
}

void NewAppsTracker::markOpened(const QString &storageId)
{
    if (!m_firstSeen.remove(storageId)) {
        return;
    }
    // Out of the dates, still in the baseline: never new again.
    KConfigGroup dates = m_config->group(kGroup).group(kFirstSeenGroup);
    dates.deleteEntry(storageId);
    ConfigSync::now(dates);
    recompute();
}

void NewAppsTracker::recompute()
{
    const QDate today = QDate::currentDate();
    QSet<QString> next;
    for (auto it = m_firstSeen.cbegin(); it != m_firstSeen.cend(); ++it) {
        if (!withinWindow(it.value(), today)) {
            continue; // window lapsed
        }
        if (m_usedApps && m_usedApps->isUsed(it.key())) {
            continue; // already launched → no longer new (Kickoff's score clear)
        }
        next.insert(it.key());
    }
    if (next != m_new) {
        m_new = std::move(next);
        Q_EMIT newAppsChanged();
    }
}
