/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "launchstatestore.h"
#include "appgridfiles.h"
#include "configsync.h"

#include "favoritesfolderlogic.h"
#include "keyvaluelist.h"

#include <KConfigGroup>
#include <KDirWatch>
#include <QDir>
#include <QSet>
#include <QTimer>

#include <algorithm>
#include <optional>

namespace
{
const QString kGroup = QStringLiteral("General");
const QString kHiddenKey = AppGridFiles::hiddenAppsKey();
const QString kRecentKey = AppGridFiles::recentAppsKey();
// Launch counts: [LaunchCounts] in the state file, one entry per app
// (<storageId>=<count>). Before, a "storageId=count" list in one key.
const QString kCountsGroup = AppGridFiles::launchCountsGroup();
const QString kLegacyCountsKey = AppGridFiles::legacyLaunchCountsKey();
const QString kLayoutKey = QStringLiteral("favoriteLayout");
// [General] in the state file: set once, never cleared.
const QString kSwipeBackLearnedKey = QStringLiteral("SwipeBackLearned");

// Folders, one group each, under [FavoriteFolders][<id>] (Name=, Members=).
// Global folders (shown in every activity) and, with scoping off, all of
// them are at the top level; an activity's own folders and its top-level
// order under [Folders][<activityId>]. Global is where a folder is stored.
const QString kFoldersGroup = QStringLiteral("Folders");
const QString kFolderDefsGroup = QStringLiteral("FavoriteFolders");
const QString kNameKey = QStringLiteral("Name");
const QString kMembersKey = QStringLiteral("Members");
// Before 2.0 was released the folders were JSON strings in one key.
const QString kLegacyFoldersKey = QStringLiteral("favoriteFolders");

// Coalesce bursts of live writes (hide, launch, recents) into one save.
constexpr int kSaveDebounceMs = 500;

constexpr auto kWriteFlags = KConfigBase::Persistent | KConfigBase::Notify;

using FavoritesFolderLogic::Folder;

QList<Folder> readFolders(const KConfigGroup &defs, bool global)
{
    QStringList ids = defs.groupList();
    ids.sort(); // groupList() has no order; folders show in token order anyway
    QList<Folder> folders;
    for (const QString &id : std::as_const(ids)) {
        const KConfigGroup g = defs.group(id);
        folders.append(Folder{id, g.readEntry(kNameKey, QString()), g.readEntry(kMembersKey, QStringList()), global});
    }
    return folders;
}

// Writes @p folders into @p defs and deletes the ones of @p before - what
// this launcher last loaded or saved there - that are gone. Not every group
// it does not hold: a folder the other launcher made, merged in by a sync
// before this one reloaded, went with this one's next edit (review
// 2026-12-15, Z7-SO).
void writeFolders(KConfigGroup defs, const QList<Folder> &folders, const QList<Folder> &before, KConfigBase::WriteConfigFlags flags)
{
    QSet<QString> ids;
    for (const Folder &f : folders) {
        ids.insert(f.id);
        KConfigGroup g = defs.group(f.id);
        g.writeEntry(kNameKey, f.name, flags);
        g.writeEntry(kMembersKey, f.members, flags);
    }
    for (const Folder &f : before) {
        if (!ids.contains(f.id)) {
            defs.group(f.id).deleteGroup(flags);
        }
    }
}

// The folders of @p folders that are @p global (or not).
QList<Folder> foldersWhere(const QList<Folder> &folders, bool global)
{
    QList<Folder> out;
    for (const Folder &f : folders) {
        if (f.global == global) {
            out.append(f);
        }
    }
    return out;
}

// The folders in one canonical order, the order they load in, so a load of
// what was saved compares equal to it.
FavoritesFolderLogic::Layout canonical(FavoritesFolderLogic::Layout layout)
{
    std::sort(layout.folders.begin(), layout.folders.end(), [](const Folder &a, const Folder &b) {
        return a.id < b.id;
    });
    return layout;
}
}

LaunchStateStore::LaunchStateStore(const KSharedConfig::Ptr &config, const KSharedConfig::Ptr &state, QObject *parent)
    : QObject(parent)
    , m_config(config ? config : KSharedConfig::openConfig(AppGridFiles::config()))
    , m_state(state ? state : (config ? config : KSharedConfig::openStateConfig(AppGridFiles::state())))
{
    migrate();
    load();

    m_saveTimer = new QTimer(this);
    m_saveTimer->setSingleShot(true);
    m_saveTimer->setInterval(kSaveDebounceMs);
    connect(m_saveTimer, &QTimer::timeout, this, &LaunchStateStore::save);

    // Coalesce the burst of per-group configChanged a single write emits into one
    // reparse — without this, a save touching [General] + a [Folders] group would
    // reparse the file (disk I/O) once per group.
    m_reloadTimer = new QTimer(this);
    m_reloadTimer->setSingleShot(true);
    m_reloadTimer->setInterval(0);
    connect(m_reloadTimer, &QTimer::timeout, this, &LaunchStateStore::reloadFromExternalChange);

    // Pick up changes made by another launcher process or applet instance, in
    // either file. Both are ours, so any change is relevant; our own writes
    // reload to identical values (reloadFromExternalChange only emits on a
    // real change), so no self-notification guard is needed.
    m_watcher = watch(m_config);
    if (m_state != m_config) {
        m_stateWatcher = watch(m_state);
    }
}

KConfigWatcher::Ptr LaunchStateStore::watch(const KSharedConfig::Ptr &config)
{
    // KConfigWatcher watches a file opened by name in the config location
    // only. The state file is opened by its absolute path (openStateConfig):
    // KConfigWatcher warned "Watching absolute paths is not supported" and
    // watched nothing, so a launch in the daemon never reached a Panel
    // widget's recents (found in CI's warnings, 2026-12-14). Such a file is
    // watched on disk.
    if (QDir::isAbsolutePath(config->name())) {
        auto *files = new KDirWatch(this);
        files->addFile(config->name());
        connect(files, &KDirWatch::dirty, m_reloadTimer, qOverload<>(&QTimer::start));
        connect(files, &KDirWatch::created, m_reloadTimer, qOverload<>(&QTimer::start));
        return {};
    }
    KConfigWatcher::Ptr watcher = KConfigWatcher::create(config);
    connect(watcher.data(), &KConfigWatcher::configChanged, m_reloadTimer, qOverload<>(&QTimer::start));
    return watcher;
}

LaunchStateStore::~LaunchStateStore()
{
    // A change in the last moments before quitting would otherwise be lost.
    if (m_saveTimer->isActive()) {
        save();
    }
}

QStringList LaunchStateStore::hiddenApps() const
{
    return m_book.hidden();
}

QStringList LaunchStateStore::recentApps() const
{
    return m_book.recent();
}

QVariantMap LaunchStateStore::launchCounts() const
{
    return m_book.launchCountsMap();
}

void LaunchStateStore::setHiddenApps(const QStringList &list)
{
    if (!m_book.setHidden(list)) {
        return;
    }
    scheduleSave();
    Q_EMIT hiddenAppsChanged();
}

void LaunchStateStore::setRecentApps(const QStringList &list)
{
    if (!m_book.setRecent(list)) {
        return;
    }
    scheduleSave();
    Q_EMIT recentAppsChanged();
    Q_EMIT usageChanged(true, false);
}

void LaunchStateStore::setLaunchCounts(const QVariantMap &counts)
{
    if (!m_book.setLaunchCountsFromMap(counts)) {
        return;
    }
    scheduleSave();
    Q_EMIT launchCountsChanged();
    Q_EMIT usageChanged(false, true);
}

void LaunchStateStore::hide(const QString &storageId)
{
    if (!m_book.hide(storageId)) {
        return;
    }
    scheduleSave();
    Q_EMIT hiddenAppsChanged();
}

void LaunchStateStore::unhide(const QString &storageId)
{
    if (!m_book.unhide(storageId)) {
        return;
    }
    scheduleSave();
    Q_EMIT hiddenAppsChanged();
}

void LaunchStateStore::recordLaunch(const QString &key)
{
    if (key.isEmpty()) {
        return;
    }
    // The count first, so a "Most used" sort reacting to the recents change
    // already sees this launch.
    m_book.bumpLaunch(key);
    m_book.recordRecent(key, RecentHistoryLength);
    scheduleSave();
    Q_EMIT launchCountsChanged();
    Q_EMIT recentAppsChanged();
    Q_EMIT usageChanged(true, true);
}

void LaunchStateStore::setFavoriteArrangement(const FavoritesFolderLogic::Layout &arrangement)
{
    const FavoritesFolderLogic::Layout next = canonical(arrangement);
    if (next == m_arrangement) {
        return;
    }
    m_arrangement = next;
    m_saveTimer->stop();
    save();
}

void LaunchStateStore::refresh()
{
    reloadFromExternalChange();
}

void LaunchStateStore::migrate()
{
    bool changed = false;
    // The recents and launch counts are state: out of appgridrc, into the
    // state file - unless that already has them (another launcher was first).
    if (m_state != m_config) {
        KConfigGroup from = m_config->group(kGroup);
        KConfigGroup to = m_state->group(kGroup);
        for (const QString &key : {kRecentKey, kLegacyCountsKey}) {
            if (!from.hasKey(key)) {
                continue;
            }
            if (!to.hasKey(key)) {
                to.writeEntry(key, from.readEntry(key, QStringList()), kWriteFlags);
            }
            from.deleteEntry(key, kWriteFlags);
            changed = true;
        }
    }
    // The launch counts of a pre-release: a "storageId=count" list, each
    // pair an entry of its own group now.
    KConfigGroup stateGeneral = m_state->group(kGroup);
    if (stateGeneral.hasKey(kLegacyCountsKey)) {
        KConfigGroup counts = m_state->group(kCountsGroup);
        if (counts.keyList().isEmpty()) {
            const QVariantMap legacy = countsFromList(stateGeneral.readEntry(kLegacyCountsKey, QStringList()));
            for (auto it = legacy.cbegin(); it != legacy.cend(); ++it) {
                counts.writeEntry(it.key(), it.value().toInt(), kWriteFlags);
            }
        }
        stateGeneral.deleteEntry(kLegacyCountsKey, kWriteFlags);
        changed = true;
    }
    // The folders of a 2.0 pre-release: JSON strings in one key, at the top
    // level and per activity. Each becomes its own group.
    const auto convert = [&changed](KConfigGroup parent, const KConfigGroup &defs) {
        if (!parent.hasKey(kLegacyFoldersKey)) {
            return;
        }
        if (defs.groupList().isEmpty()) {
            const QStringList json = parent.readEntry(kLegacyFoldersKey, QStringList());
            writeFolders(defs, FavoritesFolderLogic::foldersFromVariant(FavoritesFolderLogic::foldersFromJsonList(json)), {}, kWriteFlags);
        }
        parent.deleteEntry(kLegacyFoldersKey, kWriteFlags);
        changed = true;
    };
    convert(m_config->group(kGroup), m_config->group(kFolderDefsGroup));
    const KConfigGroup activities = m_config->group(kFoldersGroup);
    const QStringList ids = activities.groupList();
    for (const QString &id : ids) {
        convert(activities.group(id), activities.group(id).group(kFolderDefsGroup));
    }
    if (changed) {
        ConfigSync::now(*m_config);
        ConfigSync::now(*m_state);
    }
}

void LaunchStateStore::load()
{
    const KConfigGroup group = m_config->group(kGroup);
    const KConfigGroup stateGroup = m_state->group(kGroup);
    m_book.setHidden(group.readEntry(kHiddenKey, QStringList()));
    m_book.setRecent(stateGroup.readEntry(kRecentKey, QStringList()));
    m_swipeBackLearned = stateGroup.readEntry(kSwipeBackLearnedKey, false);
    QVariantMap counts;
    const QMap<QString, QString> entries = m_state->group(kCountsGroup).entryMap();
    for (auto it = entries.cbegin(); it != entries.cend(); ++it) {
        counts.insert(it.key(), it.value().toInt());
    }
    m_book.setLaunchCountsFromMap(counts);
    m_savedHidden = m_book.hidden();
    m_savedRecent = m_book.recent();
    m_savedCounts = m_book.launchCounts();
    loadFolders();
}

void LaunchStateStore::pruneActivities(const QStringList &activityIds)
{
    // Empty means KActivities isn't ready — don't mistake that for "no activities"
    // and wipe every per-activity layout.
    if (activityIds.isEmpty()) {
        return;
    }
    KConfigGroup folders = m_config->group(kFoldersGroup);
    bool removed = false;
    const QStringList subGroups = folders.groupList();
    for (const QString &sub : subGroups) {
        if (!activityIds.contains(sub)) {
            // Notify, as every write here: the other launcher drops it too
            // (review 2026-12-14 second round, C11-DS).
            folders.group(sub).deleteGroup(kWriteFlags);
            removed = true;
        }
    }
    // Delete in memory; let the debounced save flush it, off this signal path.
    if (removed) {
        scheduleSave();
    }
}

void LaunchStateStore::loadFolders()
{
    const KConfigGroup globalDefs = m_config->group(kFolderDefsGroup);
    if (m_activity.isEmpty()) {
        // Scoping off: every folder at the top level, the order in [General].
        m_arrangement = {readFolders(globalDefs, false), m_config->group(kGroup).readEntry(kLayoutKey, QStringList())};
    } else {
        // Per-activity: the global folders plus this activity's own; the
        // activity owns the top-level order once it has one (its first edit
        // saves it). Until then it starts from the global order, so turning
        // the option on keeps the arrangement made with it off.
        const KConfigGroup local = m_config->group(kFoldersGroup).group(m_activity);
        const QStringList order =
            local.hasKey(kLayoutKey) ? local.readEntry(kLayoutKey, QStringList()) : m_config->group(kGroup).readEntry(kLayoutKey, QStringList());
        m_arrangement = {readFolders(globalDefs, true) + readFolders(local.group(kFolderDefsGroup), false), order};
    }
    m_arrangement = canonical(m_arrangement);
    m_savedArrangement = m_arrangement;
}

void LaunchStateStore::saveFolders()
{
    const QList<Folder> &now = m_arrangement.folders;
    const QList<Folder> &before = m_savedArrangement.folders;
    if (m_activity.isEmpty()) {
        writeFolders(m_config->group(kFolderDefsGroup), now, before, kWriteFlags);
        m_config->group(kGroup).writeEntry(kLayoutKey, m_arrangement.tokens, kWriteFlags);
        return;
    }
    // Split by the global flag: global folders at the top level, the
    // activity's own ones and its order under [Folders][<activity>].
    writeFolders(m_config->group(kFolderDefsGroup), foldersWhere(now, true), foldersWhere(before, true), kWriteFlags);
    KConfigGroup local = m_config->group(kFoldersGroup).group(m_activity);
    writeFolders(local.group(kFolderDefsGroup), foldersWhere(now, false), foldersWhere(before, false), kWriteFlags);
    local.writeEntry(kLayoutKey, m_arrangement.tokens, kWriteFlags);
}

void LaunchStateStore::setActivity(const QString &activityId)
{
    if (m_activity == activityId) {
        return;
    }
    // Flush the outgoing activity's pending edits before the in-memory layout is
    // replaced — m_activity still points at it, so they save to the right group.
    if (m_saveTimer->isActive()) {
        m_saveTimer->stop();
        save();
    }
    m_activity = activityId;
    const FavoritesFolderLogic::Layout prev = m_arrangement;
    loadFolders();
    if (m_arrangement != prev) {
        Q_EMIT favoriteArrangementChanged();
    }
}

void LaunchStateStore::setScope(const QString &activityId, bool known)
{
    if (!known) {
        // Edits made in the scope still in force save there, then hold.
        if (m_saveTimer->isActive()) {
            m_saveTimer->stop();
            save();
        }
        m_scopeKnown = false;
        return;
    }
    // While unknown, setActivity()'s flush writes no folders (review
    // 2026-12-13, C5-DS); the activity's layout then replaces the held edit.
    setActivity(activityId);
    m_scopeKnown = true;
    // Scoping turned off before the activity was known: the held edit was
    // made on the shared layout, which is the scope again - save it.
    if (m_arrangement != m_savedArrangement) {
        scheduleSave();
    }
}

void LaunchStateStore::scheduleSave()
{
    m_saveTimer->start();
}

void LaunchStateStore::save()
{
    // Notify: emit the D-Bus change signal on sync so another launcher process's
    // KConfigWatcher fires and re-reads — without it the other variant only sees
    // the change on its next restart.
    // Only what changed here: sync() then merges the keys we left alone from
    // disk, so the other launcher's concurrent change to them survives.
    KConfigGroup group = m_config->group(kGroup);
    KConfigGroup stateGroup = m_state->group(kGroup);
    const QStringList hidden = m_book.hidden();
    if (hidden != m_savedHidden) {
        group.writeEntry(kHiddenKey, hidden, kWriteFlags);
        m_savedHidden = hidden;
    }
    const QStringList recent = m_book.recent();
    if (recent != m_savedRecent) {
        stateGroup.writeEntry(kRecentKey, recent, kWriteFlags);
        m_savedRecent = recent;
    }
    // Per app, only the counts that changed here: another launcher's launch
    // of a different app, saved meanwhile, stays.
    const QHash<QString, int> &counts = m_book.launchCounts();
    if (counts != m_savedCounts) {
        KConfigGroup countsGroup = m_state->group(kCountsGroup);
        for (auto it = counts.cbegin(); it != counts.cend(); ++it) {
            if (m_savedCounts.value(it.key()) != it.value()) {
                countsGroup.writeEntry(it.key(), it.value(), kWriteFlags);
            }
        }
        for (auto it = m_savedCounts.cbegin(); it != m_savedCounts.cend(); ++it) {
            if (!counts.contains(it.key())) {
                countsGroup.deleteEntry(it.key(), kWriteFlags);
            }
        }
        m_savedCounts = counts;
    }
    if (m_scopeKnown && m_arrangement != m_savedArrangement) {
        saveFolders();
        m_savedArrangement = m_arrangement;
    }
    ConfigSync::now(*m_config);
    ConfigSync::now(*m_state);
}

void LaunchStateStore::reloadFromExternalChange()
{
    // Flush our own pending edits first: load() below overwrites every member
    // from disk, so without this an external change landing mid-debounce would
    // drop a local hide/reorder that hadn't been written yet. save()'s sync()
    // re-reads and merges the other process's groups, so we keep theirs too.
    if (m_saveTimer->isActive()) {
        m_saveTimer->stop();
        save();
    }

    const QStringList hidden = m_book.hidden();
    const QStringList recent = m_book.recent();
    const QHash<QString, int> counts = m_book.launchCounts();
    const FavoritesFolderLogic::Layout arrangement = m_arrangement;
    const bool swipeBackLearnedBefore = m_swipeBackLearned;

    // An edit held while the scope is unknown (it cannot be saved yet, see
    // setScope) is not in the files: what load() reads would drop it, and
    // FavoritesStore re-reads before every edit (review 2026-12-18).
    const bool holding = !m_scopeKnown && m_arrangement != m_savedArrangement;

    // openConfig() shares one in-memory copy per file; reparse so the read below
    // sees the on-disk change the watcher just announced.
    m_config->reparseConfiguration();
    if (m_state != m_config) {
        m_state->reparseConfiguration();
    }
    load();
    if (holding) {
        m_arrangement = arrangement;
    }

    if (m_book.hidden() != hidden) {
        Q_EMIT hiddenAppsChanged();
    }
    const bool recentsChanged = m_book.recent() != recent;
    const bool countsChanged = m_book.launchCounts() != counts;
    if (recentsChanged) {
        Q_EMIT recentAppsChanged();
    }
    if (countsChanged) {
        Q_EMIT launchCountsChanged();
    }
    if (recentsChanged || countsChanged) {
        Q_EMIT usageChanged(recentsChanged, countsChanged);
    }
    if (m_arrangement != arrangement) {
        Q_EMIT favoriteArrangementChanged();
    }
    if (m_swipeBackLearned != swipeBackLearnedBefore) {
        Q_EMIT swipeBackLearnedChanged();
    }
}

void LaunchStateStore::learnSwipeBack()
{
    if (m_swipeBackLearned) {
        return;
    }
    m_swipeBackLearned = true;
    // Only ever set, so no other launcher's write can be lost to it: written
    // now, outside the diffing save().
    m_state->group(kGroup).writeEntry(kSwipeBackLearnedKey, true, kWriteFlags);
    ConfigSync::now(*m_state);
    Q_EMIT swipeBackLearnedChanged();
}

QVariantMap LaunchStateStore::countsFromList(const QStringList &list)
{
    return KeyValueList::fromList<QVariantMap>(list, [](const QString &value) {
        return std::optional<int>(value.toInt());
    });
}
