/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "favorites/favoritesstore.h"

#include "apps/appactionid.h"
#include "apps/appurl.h"

#include <algorithm>
#include <utility>

using namespace FavoritesFolderLogic;

FavoritesStore::FavoritesStore(FavoritesBackend *backend, QObject *parent)
    : QObject(parent)
    , m_backend(backend)
{
    m_sweep.setSingleShot(true);
    connect(&m_sweep, &QTimer::timeout, this, &FavoritesStore::sweep);
}

void FavoritesStore::setMenuIdResolver(FavoriteId::MenuIdResolver resolver)
{
    m_keys = FavoriteKeys(std::move(resolver));
}

FavoriteKey FavoritesStore::keyOf(const QString &anySpelling) const
{
    return m_keys.of(anySpelling);
}

void FavoritesStore::setPendingExpiry(int milliseconds)
{
    m_expiryMs = milliseconds;
}

// --- What the sources say ---

void FavoritesStore::setFreshen(std::function<void()> callback)
{
    m_freshen = std::move(callback);
}

void FavoritesStore::freshen()
{
    if (!m_freshen || m_freshening) {
        return;
    }
    m_freshening = true;
    m_freshen();
    m_freshening = false;
}

FavoritesStore::Layout FavoritesStore::reordered(const Layout &fresh, const Layout &order)
{
    const auto inOrder = [](const QStringList &wanted, const QStringList &have) {
        QStringList out;
        for (const QString &item : wanted) {
            if (have.contains(item) && !out.contains(item)) {
                out.append(item);
            }
        }
        for (const QString &item : have) {
            if (!out.contains(item)) {
                out.append(item);
            }
        }
        return out;
    };
    Layout out = fresh;
    out.tokens = inOrder(order.tokens, fresh.tokens);
    for (Folder &f : out.folders) {
        const int idx = folderIndex(order, f.id);
        if (idx >= 0) {
            f.members = inOrder(order.folders.at(idx).members, f.members);
        }
    }
    return out;
}

void FavoritesStore::setMembers(const QStringList &resources)
{
    QList<FavoriteKey> listed;
    QSet<FavoriteKey> set;
    for (const QString &resource : resources) {
        const FavoriteKey key = keyOf(resource);
        if (!key.isEmpty() && !set.contains(key)) {
            listed.append(key);
            set.insert(key);
        }
    }
    // KActivities repeats itself: the same list again is no news.
    if (m_known && listed == m_members) {
        return;
    }
    // Adds KActivities now lists are stored where they show: what the user
    // saw - every add still waiting in its place - read before the list
    // changes. Placing each again by its index, on what is stored without
    // the adds still waiting, put it one further for each of those before
    // it (an index counts the entries shown).
    const bool confirming = std::any_of(m_pending.cbegin(), m_pending.cend(), [&set](const Pending &p) {
        return set.contains(p.key);
    });
    Layout seen;
    if (confirming) {
        freshen();
        seen = shown();
    }
    m_known = true;
    m_members = std::move(listed);
    m_memberSet = std::move(set);
    // A removal KActivities carried out is done.
    for (auto it = m_removing.begin(); it != m_removing.end();) {
        it = m_memberSet.contains(it.key()) ? std::next(it) : m_removing.erase(it);
    }
    // An add KActivities lists is confirmed: stored where it showed.
    QList<Pending> confirmed;
    for (auto it = m_pending.begin(); it != m_pending.end();) {
        if (m_memberSet.contains(it->key)) {
            confirmed.append(*it);
            it = m_pending.erase(it);
        } else {
            ++it;
        }
    }
    if (!confirmed.isEmpty()) {
        Layout next = seen;
        for (const Pending &p : std::as_const(m_pending)) {
            next = removeApp(next, p.key.toString()); // still waiting
        }
        edit(next);
    }
    planSweep();
    Q_EMIT changed();
}

void FavoritesStore::setStoredArrangement(const Layout &stored)
{
    const Layout next = normalize(canonical(stored));
    if (next == m_arrangement) {
        return;
    }
    m_arrangement = next;
    Q_EMIT changed();
}

void FavoritesStore::setHidden(const QStringList &storageIds)
{
    QSet<QString> next(storageIds.cbegin(), storageIds.cend());
    if (next == m_hidden) {
        return;
    }
    m_hidden = std::move(next);
    Q_EMIT changed();
}

// --- What there is ---

bool FavoritesStore::isFavorite(const FavoriteKey &key) const
{
    return m_memberSet.contains(key) && !m_removing.contains(key);
}

bool FavoritesStore::isShown(const FavoriteKey &key) const
{
    if (key.isEmpty() || isHidden(key) || m_removing.contains(key)) {
        return false;
    }
    return !m_known || m_memberSet.contains(key) || isPending(key);
}

QList<FavoriteKey> FavoritesStore::order() const
{
    QList<FavoriteKey> out;
    const auto take = [this, &out](const QString &id) {
        const FavoriteKey key = keyOf(id);
        if (isFavorite(key)) {
            out.append(key);
        }
    };
    for (const QString &token : m_arrangement.tokens) {
        if (isAppToken(token)) {
            take(tokenPayload(token));
        } else if (isFolderToken(token)) {
            const int idx = folderIndex(m_arrangement, tokenPayload(token));
            if (idx >= 0) {
                for (const QString &member : m_arrangement.folders.at(idx).members) {
                    take(member);
                }
            }
        }
    }
    return out;
}

FavoritesStore::Layout FavoritesStore::shown() const
{
    Layout out = base();
    for (const Pending &p : m_pending) {
        out = placed(out, p.key, p.where);
    }
    return out;
}

QString FavoritesStore::folderOf(const FavoriteKey &key) const
{
    if (!isShown(key)) {
        return {};
    }
    const Layout layout = shown();
    for (const Folder &f : layout.folders) {
        if (f.members.contains(key.toString())) {
            return f.id;
        }
    }
    return {};
}

// --- What the user does ---

void FavoritesStore::add(const QList<FavoriteKey> &keys, const Placement &where)
{
    freshen();
    Layout moved = base();
    bool movedAny = false;
    bool pendingChanged = false;
    int at = where.at;
    for (const FavoriteKey &key : keys) {
        if (key.isEmpty()) {
            continue;
        }
        // Each at its own place, in the order given; one that stays where
        // it is takes none (no gap).
        const Placement here{where.folderId, at};
        if (isFavorite(key)) {
            const bool nowhere = where.folderId.isEmpty() && where.at < 0;
            const bool there = !where.folderId.isEmpty() && folderOf(key) == where.folderId;
            if (!nowhere && !there) {
                moved = placed(moved, key, here);
                movedAny = true;
                if (at >= 0) {
                    ++at;
                }
            }
            continue;
        }
        if (at >= 0) {
            ++at;
        }
        // Not listed (or on its way out): an add on its way, linked once.
        const bool waiting = isPending(key);
        m_removing.remove(key);
        m_pending.erase(std::remove_if(m_pending.begin(),
                                       m_pending.end(),
                                       [&key](const Pending &p) {
                                           return p.key == key;
                                       }),
                        m_pending.end());
        m_pending.append({key, here, QDeadlineTimer(m_expiryMs)});
        if (!waiting) {
            m_backend->link(key);
        }
        pendingChanged = true;
    }
    if (movedAny) {
        edit(moved);
    }
    if (pendingChanged) {
        planSweep();
        Q_EMIT changed();
    }
}

void FavoritesStore::remove(const FavoriteKey &key)
{
    if (key.isEmpty()) {
        return;
    }
    m_backend->unlink(key);
    forget(key);
}

void FavoritesStore::forget(const FavoriteKey &key)
{
    freshen();
    if (key.isEmpty()) {
        return;
    }
    m_pending.erase(std::remove_if(m_pending.begin(),
                                   m_pending.end(),
                                   [&key](const Pending &p) {
                                       return p.key == key;
                                   }),
                    m_pending.end());
    if (m_memberSet.contains(key)) {
        m_removing.insert(key, QDeadlineTimer(m_expiryMs));
    }
    edit(removeApp(base(), key.toString()));
    planSweep();
    Q_EMIT changed();
}

void FavoritesStore::pinToActivities(const FavoriteKey &key, const QStringList &activityIds)
{
    // Anything, not only a favourite here: one pinned to another activity
    // only is pinned back from here, and an app is favourited on an
    // activity in one step. No preview: whether it shows here is
    // KActivities' to say - listed, it lands at the end.
    if (!key.isEmpty()) {
        // Pinned: kept - a removal on its way is called off.
        if (m_removing.remove(key) > 0) {
            Q_EMIT changed();
        }
        m_backend->pinToActivities(key, activityIds);
    }
}

QString FavoritesStore::createFolder(const QList<FavoriteKey> &keys, const QString &name)
{
    freshen();
    const QString id = newFolderId();
    QStringList placedNow;
    QList<FavoriteKey> waiting;
    for (const FavoriteKey &key : keys) {
        if (key.isEmpty()) {
            continue;
        }
        if (isFavorite(key)) {
            placedNow.append(key.toString());
        } else {
            waiting.append(key);
        }
    }
    edit(FavoritesFolderLogic::createFolder(base(), id, placedNow, name));
    if (!waiting.isEmpty()) {
        add(waiting, {id});
    }
    return id;
}

QString FavoritesStore::createEmptyFolder(const QString &name)
{
    freshen();
    const QString id = newFolderId();
    edit(FavoritesFolderLogic::createFolder(base(), id, {}, name));
    return id;
}

void FavoritesStore::removeFromFolder(const QString &folderId, const FavoriteKey &key)
{
    freshen();
    edit(FavoritesFolderLogic::removeFromFolder(base(), folderId, key.toString()));
}

void FavoritesStore::rename(const QString &folderId, const QString &name)
{
    freshen();
    edit(renameFolder(base(), folderId, name));
}

void FavoritesStore::setFolderGlobal(const QString &folderId, bool global)
{
    freshen();
    edit(FavoritesFolderLogic::setFolderGlobal(base(), folderId, global));
}

void FavoritesStore::ungroup(const QString &folderId)
{
    freshen();
    edit(dissolveFolder(base(), folderId));
}

bool FavoritesStore::arrange(const Layout &next)
{
    // What a layout holds, apart from its order: its folders and its apps.
    const auto contents = [](const Layout &layout) {
        QSet<QString> folders;
        QSet<QString> apps;
        for (const Folder &f : layout.folders) {
            folders.insert(f.id);
            apps.unite(QSet<QString>(f.members.cbegin(), f.members.cend()));
        }
        for (const QString &token : layout.tokens) {
            if (isAppToken(token)) {
                apps.insert(tokenPayload(token));
            }
        }
        return std::pair{folders, apps};
    };
    // An add still waiting may be in it (the view sorts what shows): it
    // keeps waiting where it goes, and the rest is the reorder.
    Layout candidate = normalize(canonical(next));
    for (const Pending &p : std::as_const(m_pending)) {
        candidate = removeApp(candidate, p.key.toString());
    }
    if (contents(candidate) != contents(base())) {
        return false;
    }
    // A reorder of what showed: its order, on what is stored now - another
    // launcher's edit since (a folder renamed, an app added) stays.
    freshen();
    const Layout before = m_arrangement;
    edit(reordered(base(), candidate));
    return m_arrangement != before;
}

// --- Inside ---

FavoritesStore::Layout FavoritesStore::canonical(const Layout &layout) const
{
    Layout out = layout;
    for (Folder &f : out.folders) {
        for (QString &member : f.members) {
            member = keyOf(member).toString();
        }
    }
    for (QString &token : out.tokens) {
        if (!isFolderToken(token)) {
            token = appToken(keyOf(tokenPayload(token)).toString());
        }
    }
    return out;
}

FavoritesStore::Layout FavoritesStore::base() const
{
    QStringList placeable;
    placeable.reserve(m_members.size());
    for (const FavoriteKey &key : m_members) {
        if (!m_removing.contains(key)) {
            placeable.append(key.toString());
        }
    }
    return materialize(m_arrangement, placeable);
}

FavoritesStore::Layout FavoritesStore::placed(const Layout &layout, const FavoriteKey &key, const Placement &where)
{
    if (!where.folderId.isEmpty() && folderIndex(layout, where.folderId) >= 0) {
        const Layout in = addToFolder(layout, where.folderId, key.toString());
        const QStringList &members = in.folders.at(folderIndex(in, where.folderId)).members;
        const int last = int(members.size()) - 1;
        return where.at >= 0 && where.at < last ? moveMember(in, where.folderId, last, where.at) : in;
    }
    // insertApp() clamps: -1 would be the start, not the end. A folder that
    // is gone takes it to the end: @c at counted its members, not the top
    // level.
    const int at = where.at < 0 || !where.folderId.isEmpty() ? int(layout.tokens.size()) : where.at;
    return insertApp(layout, key.toString(), at);
}

bool FavoritesStore::isHidden(const FavoriteKey &key) const
{
    // An app's action is hidden with its app; a "?" is that action's mark
    // in an app's id only, a link's query is part of the link. An app by
    // the path of its .desktop file is hidden as it is spelt everywhere,
    // with the scheme (AppUrl::stripScheme): bare, it never matched.
    if (m_hidden.isEmpty()) {
        return false;
    }
    if (key.isDocument()) {
        return m_hidden.contains(key.toString());
    }
    return m_hidden.contains(AppUrl::stripScheme(AppUrl::Scheme + AppActionId::parse(key.toString()).storageId));
}

bool FavoritesStore::isPending(const FavoriteKey &key) const
{
    return std::any_of(m_pending.cbegin(), m_pending.cend(), [&key](const Pending &p) {
        return p.key == key;
    });
}

void FavoritesStore::edit(const Layout &next)
{
    const Layout normalized = normalize(next);
    if (normalized == m_arrangement) {
        return;
    }
    m_arrangement = normalized;
    Q_EMIT arrangementEdited();
    Q_EMIT changed();
}

void FavoritesStore::sweep()
{
    bool dropped = false;
    for (auto it = m_pending.begin(); it != m_pending.end();) {
        if (it->deadline.hasExpired()) {
            it = m_pending.erase(it);
            dropped = true;
        } else {
            ++it;
        }
    }
    for (auto it = m_removing.begin(); it != m_removing.end();) {
        if (it.value().hasExpired()) {
            it = m_removing.erase(it);
            dropped = true;
        } else {
            ++it;
        }
    }
    planSweep();
    if (dropped) {
        Q_EMIT changed();
    }
}

void FavoritesStore::planSweep()
{
    qint64 next = -1;
    const auto consider = [&next](const QDeadlineTimer &deadline) {
        const qint64 left = std::max<qint64>(0, deadline.remainingTime());
        next = next < 0 ? left : std::min(next, left);
    };
    for (const Pending &p : std::as_const(m_pending)) {
        consider(p.deadline);
    }
    for (const QDeadlineTimer &deadline : std::as_const(m_removing)) {
        consider(deadline);
    }
    if (next < 0) {
        m_sweep.stop();
    } else {
        m_sweep.start(int(next) + 1);
    }
}
