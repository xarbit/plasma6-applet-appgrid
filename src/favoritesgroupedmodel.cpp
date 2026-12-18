/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "favoritesgroupedmodel.h"

#include "appranking.h"

#include <numeric>

#include "appactionid.h"
#include "appurl.h"

#include <utility>

using namespace FavoritesFolderLogic;

FavoritesGroupedModel::FavoritesGroupedModel(QObject *parent)
    : AbstractGroupedModel(parent)
    , m_ownStore(std::make_unique<FavoritesStore>(&m_noBackend))
{
    setStore(m_ownStore.get());
}

void FavoritesGroupedModel::setStore(FavoritesStore *next)
{
    if (!next || next == m_store) {
        return;
    }
    disconnect(m_storeChanged);
    disconnect(m_storeEdited);
    m_store = next;
    m_storeChanged = connect(m_store, &FavoritesStore::changed, this, &FavoritesGroupedModel::storeChanged);
    m_storeEdited = connect(m_store, &FavoritesStore::arrangementEdited, this, &FavoritesGroupedModel::layoutEdited);
    storeChanged();
}

void FavoritesGroupedModel::storeChanged()
{
    // A drag keeps its own copy until it ends.
    const int from = std::exchange(m_movingFrom, -1);
    const int to = std::exchange(m_movingTo, -1);
    rebuildRows(from, to);
    Q_EMIT foldersChanged();
}

// --- Inputs, passed on to the store ---

void FavoritesGroupedModel::setMenuIdResolver(FavoriteId::MenuIdResolver resolver)
{
    m_store->setMenuIdResolver(std::move(resolver));
}

QString FavoritesGroupedModel::canonicalId(const QString &sid) const
{
    return keyOf(sid).toString();
}

FavoriteKey FavoritesGroupedModel::keyOf(const QString &sid) const
{
    return m_store->keyOf(sid);
}

void FavoritesGroupedModel::setStoredLayout(const Layout &arrangement)
{
    m_store->setStoredArrangement(arrangement);
}

void FavoritesGroupedModel::setFavorites(const QStringList &favorites)
{
    m_store->setMembers(favorites);
}

QVariantList FavoritesGroupedModel::favoriteFolders() const
{
    const Layout current = seen();
    QList<FavoritesFolderLogic::Folder> ordered;
    for (const QString &token : current.tokens) {
        const int idx = isFolderToken(token) ? folderIndex(current, tokenPayload(token)) : -1;
        if (idx >= 0) {
            ordered.append(current.folders.at(idx));
        }
    }
    return foldersToVariant(ordered);
}

// --- Navigation ---

void FavoritesGroupedModel::enterFolder(const QString &folderId)
{
    if (folderId.isEmpty() || folderId == m_openFolder || folderIndex(shown(), folderId) < 0) {
        return;
    }
    m_openFolder = folderId;
    rebuildRows();
    Q_EMIT pathChanged();
}

void FavoritesGroupedModel::goBack()
{
    if (m_openFolder.isEmpty()) {
        return;
    }
    m_openFolder.clear();
    rebuildRows();
    Q_EMIT pathChanged();
}

void FavoritesGroupedModel::resetToRoot()
{
    goBack();
}

QString FavoritesGroupedModel::currentFolderName() const
{
    const Layout current = shown();
    const int idx = folderIndex(current, m_openFolder);
    return idx >= 0 ? current.folders.at(idx).name : QString();
}

int FavoritesGroupedModel::indexOfApp(const QString &favoriteId) const
{
    return AbstractGroupedModel::indexOfApp(AppUrl::toFavoriteId(keyOf(favoriteId).toString()));
}

QString FavoritesGroupedModel::folderOfMember(const QString &sid) const
{
    return m_store->folderOf(keyOf(sid));
}

void FavoritesGroupedModel::setGroupingEnabled(bool enabled)
{
    if (enabled == m_groupingEnabled) {
        return;
    }
    m_groupingEnabled = enabled;
    // Only rendering changes. Leaving folders off while drilled into one makes
    // no sense, so surface back to the top level first.
    if (!m_groupingEnabled && !m_openFolder.isEmpty()) {
        m_openFolder.clear();
        Q_EMIT pathChanged();
    }
    rebuildRows();
    Q_EMIT groupingEnabledChanged();
}

void FavoritesGroupedModel::setHiddenApps(const QStringList &storageIds)
{
    m_store->setHidden(storageIds);
}

// --- User edits ---

FavoritesGroupedModel::Layout FavoritesGroupedModel::seen() const
{
    return m_store->shown();
}

QString FavoritesGroupedModel::createFolderFromMembers(const QStringList &sids, const QString &name)
{
    QList<FavoriteKey> keys;
    for (const QString &sid : sids) {
        keys.append(keyOf(sid));
    }
    // Folders do not nest: a new folder is a top-level one, even made from
    // inside a folder ("Add to Folder > New Folder" on a member). Show the
    // level it is on, or it was made out of sight - the member just left the
    // open folder (QA 2026-12-14, QA3).
    const bool leaveFolder = !m_openFolder.isEmpty();
    if (leaveFolder) {
        m_openFolder.clear();
    }
    const QString id = keys.isEmpty() ? m_store->createEmptyFolder(name) : m_store->createFolder(keys, name);
    if (leaveFolder) {
        rebuildRows();
        Q_EMIT pathChanged();
    }
    Q_EMIT folderCreated(id);
    return id;
}

QString FavoritesGroupedModel::createEmptyFolder(const QString &name)
{
    return createFolderFromMembers({}, name);
}

void FavoritesGroupedModel::addToFolder(const QString &folderId, const QString &sid)
{
    if (folderIndex(seen(), folderId) < 0) {
        return;
    }
    m_store->add({keyOf(sid)}, {folderId});
}

void FavoritesGroupedModel::removeFromFolder(const QString &folderId, const QString &sid)
{
    m_store->removeFromFolder(folderId, keyOf(sid));
}

void FavoritesGroupedModel::forgetApp(const QString &sid)
{
    m_store->forget(keyOf(sid));
}

bool FavoritesGroupedModel::isFavorite(const QString &id) const
{
    return m_store->isFavorite(keyOf(id));
}

void FavoritesGroupedModel::addFavorites(const QStringList &ids)
{
    QList<FavoriteKey> keys;
    for (const QString &id : ids) {
        keys.append(keyOf(id));
    }
    m_store->add(keys, {});
}

void FavoritesGroupedModel::removeFavorite(const QString &id)
{
    m_store->remove(keyOf(id));
}

QString FavoritesGroupedModel::dropIdOf(const QString &url) const
{
    return FavoriteId::ofDroppedUrl(QUrl(url));
}

void FavoritesGroupedModel::pinToActivities(const QString &id, const QStringList &activityIds)
{
    m_store->pinToActivities(keyOf(id), activityIds);
}

void FavoritesGroupedModel::renameFolder(const QString &folderId, const QString &name)
{
    m_store->rename(folderId, name);
}

void FavoritesGroupedModel::setFolderGlobal(const QString &folderId, bool global)
{
    m_store->setFolderGlobal(folderId, global);
}

bool FavoritesGroupedModel::isFolderGlobal(const QString &folderId) const
{
    const Layout current = seen();
    const int idx = folderIndex(current, folderId);
    return idx >= 0 && current.folders.at(idx).global;
}

void FavoritesGroupedModel::ungroupFolder(const QString &folderId)
{
    m_store->ungroup(folderId);
}

bool FavoritesGroupedModel::moveEntry(int fromRow, int toRow)
{
    // Sorted by name, the order is the alphabet's: nothing to move.
    if (m_sortAlphabetically) {
        return false;
    }
    if (m_session.active) {
        return false;
    }
    const Layout base = seen();
    const Layout next = moved(base, fromRow, toRow);
    if (next == base) {
        return false;
    }
    // The store's change lands as this move, animated - during the call
    // (its signal is synchronous); cleared after it either way.
    m_movingFrom = fromRow;
    m_movingTo = toRow;
    const bool arranged = m_store->arrange(next);
    m_movingFrom = m_movingTo = -1;
    return arranged;
}

// --- Drag session ---

bool FavoritesGroupedModel::beginDrag(int row)
{
    // Sorted by name, the order is the alphabet's: nothing to move.
    if (m_sortAlphabetically) {
        return false;
    }
    cancelDrag();
    if (row < 0 || row >= m_rowSources.size()) {
        return false;
    }
    const RowSource source = m_rowSources.at(row);
    const bool insideFolder = m_groupingEnabled && !m_openFolder.isEmpty();
    // A folded-out member (grouping off) is not a top-level entry.
    if (!insideFolder && source.member >= 0) {
        return false;
    }
    const Row &entry = visibleRows().at(row);
    m_session = Session{true, seen(), entry.type == AbstractGroupedModel::App ? AppUrl::stripScheme(entry.favoriteId) : QString(), entry.folderId, false};
    Q_EMIT draggingChanged();
    return true;
}

bool FavoritesGroupedModel::beginDragNew(const QString &sid, int row)
{
    const QString one = keyOf(sid).toString();
    if (one.isEmpty()) {
        return false;
    }
    // Already shown here: it is a reorder, not an add.
    const int existing = indexOfApp(AppUrl::toFavoriteId(one));
    if (existing >= 0) {
        return beginDrag(existing);
    }
    cancelDrag();
    const Layout base = seen();
    Layout preview;
    const bool insideFolder = m_groupingEnabled && !m_openFolder.isEmpty();
    if (insideFolder) {
        preview = FavoritesFolderLogic::addToFolder(base, m_openFolder, one);
        const int idx = folderIndex(preview, m_openFolder);
        const int last = idx >= 0 ? int(preview.folders.at(idx).members.size()) - 1 : -1;
        if (row >= 0 && row < m_rowSources.size() && last >= 0) {
            preview = moveMember(preview, m_openFolder, last, m_rowSources.at(row).member);
        }
    } else {
        const int at = (row >= 0 && row < m_rowSources.size() && m_rowSources.at(row).member < 0) ? m_rowSources.at(row).token : int(base.tokens.size());
        preview = insertApp(base, one, at);
    }
    m_session = Session{true, preview, one, QString(), true};
    rebuildRows();
    Q_EMIT draggingChanged();
    return true;
}

int FavoritesGroupedModel::dragRow() const
{
    if (!m_session.active) {
        return -1;
    }
    return m_session.folderId.isEmpty() ? indexOfApp(AppUrl::toFavoriteId(m_session.sid)) : indexOfFolder(m_session.folderId);
}

void FavoritesGroupedModel::dragTo(int row)
{
    const int from = dragRow();
    if (from < 0 || row < 0 || row >= rowCount() || row == from) {
        return;
    }
    const Layout next = moved(m_session.preview, from, row);
    if (next == m_session.preview) {
        return;
    }
    m_session.preview = next;
    rebuildRows(from, row);
}

void FavoritesGroupedModel::commitDrag()
{
    if (!m_session.active) {
        return;
    }
    const Session session = std::exchange(m_session, Session{});
    Q_EMIT draggingChanged();
    if (!session.isNew) {
        // A reorder: the store keeps it, or the rows go back.
        if (!m_store->arrange(session.preview)) {
            rebuildRows();
        }
        return;
    }
    // An app dragged in: added where it was dropped - in the open folder at
    // its place among the members, or at its top-level place.
    FavoritesStore::Placement where;
    const QString token = appToken(session.sid);
    for (const FavoritesFolderLogic::Folder &f : session.preview.folders) {
        const int at = int(f.members.indexOf(session.sid));
        if (at >= 0) {
            where = {f.id, at};
        }
    }
    if (where.folderId.isEmpty()) {
        where.at = int(session.preview.tokens.indexOf(token));
    }
    m_store->add({keyOf(session.sid)}, where);
    rebuildRows();
}

void FavoritesGroupedModel::cancelDrag()
{
    if (!m_session.active) {
        return;
    }
    m_session = Session{};
    rebuildRows();
    Q_EMIT draggingChanged();
}

// --- Rows ---

FavoritesGroupedModel::Layout FavoritesGroupedModel::shown() const
{
    return m_session.active ? m_session.preview : seen();
}

bool FavoritesGroupedModel::isShown(const QString &sid) const
{
    if (m_session.active && m_session.isNew && sid == m_session.sid) {
        return true;
    }
    return m_store->isShown(keyOf(sid));
}

AbstractGroupedModel::Row FavoritesGroupedModel::appRow(const QString &sid)
{
    Row row;
    row.type = AbstractGroupedModel::App;
    row.favoriteId = AppUrl::toFavoriteId(sid);
    return row;
}

QList<AbstractGroupedModel::Row> FavoritesGroupedModel::buildRows(const Layout &arrangement, QList<RowSource> &sources) const
{
    QList<Row> rows;
    sources.clear();

    const auto shownMembers = [this](const QStringList &members) {
        QStringList out;
        for (const QString &m : members) {
            if (isShown(m)) {
                out.append(m);
            }
        }
        return out;
    };

    // Drilled into a folder (grouping only): its shown members.
    if (m_groupingEnabled && !m_openFolder.isEmpty()) {
        const int idx = folderIndex(arrangement, m_openFolder);
        if (idx >= 0) {
            const int token = int(arrangement.tokens.indexOf(folderToken(m_openFolder)));
            const QStringList &members = arrangement.folders.at(idx).members;
            for (int m = 0; m < members.size(); ++m) {
                if (isShown(members.at(m))) {
                    rows.append(appRow(members.at(m)));
                    sources.append({token, m});
                }
            }
        }
        return rows;
    }

    for (int t = 0; t < arrangement.tokens.size(); ++t) {
        const QString &token = arrangement.tokens.at(t);
        if (isFolderToken(token)) {
            const int idx = folderIndex(arrangement, tokenPayload(token));
            if (idx < 0) {
                continue;
            }
            const FavoritesFolderLogic::Folder &f = arrangement.folders.at(idx);
            if (m_groupingEnabled) {
                rows.append({AbstractGroupedModel::Folder, {}, f.id, f.name, shownMembers(f.members)});
                sources.append({t, -1});
            } else {
                // Grouping off: the folder folds out in place, so toggling
                // grouping never reorders the favourites (#200).
                for (int m = 0; m < f.members.size(); ++m) {
                    if (isShown(f.members.at(m))) {
                        rows.append(appRow(f.members.at(m)));
                        sources.append({t, m});
                    }
                }
            }
        } else if (isAppToken(token)) {
            const QString sid = tokenPayload(token);
            if (isShown(sid)) {
                rows.append(appRow(sid));
                sources.append({t, -1});
            }
        }
    }
    return rows;
}

void FavoritesGroupedModel::rebuildRows(int movedFrom, int movedTo)
{
    // The open folder is gone (ungrouped, or another launcher removed it):
    // back to the top level, and say so for the back affordance.
    if (!m_openFolder.isEmpty() && folderIndex(shown(), m_openFolder) < 0) {
        m_openFolder.clear();
        Q_EMIT pathChanged();
    }
    QList<RowSource> sources;
    QList<Row> rows = buildRows(shown(), sources);
    if (m_sortAlphabetically) {
        // By name, folders and apps alike, sources kept beside their rows. The
        // alphabetical favourites were the app model's rows, which hold only
        // menu apps: a preferred:// favourite, an action or a document vanished
        // there (review 2026-12-14, A1-GLM).
        QList<int> order(rows.size());
        std::iota(order.begin(), order.end(), 0);
        // Each name resolved once, not per compare; ordered as the app grid
        // orders names (review 2026-12-14 second round, C3-DS).
        QStringList names;
        names.reserve(rows.size());
        for (const Row &row : std::as_const(rows)) {
            const QString name = row.type == Folder ? row.name : appName(row.favoriteId);
            names.append(name.isEmpty() ? row.favoriteId : name);
        }
        // Folders first, then the apps, each by name - as a file manager
        // lists them (#243: a space before a folder's name did it).
        std::stable_sort(order.begin(), order.end(), [&names, &rows](int a, int b) {
            const bool folderA = rows.at(a).type == Folder;
            const bool folderB = rows.at(b).type == Folder;
            if (folderA != folderB) {
                return folderA;
            }
            return AppRanking::compareNames(names.at(a), names.at(b)) < 0;
        });
        QList<Row> sortedRows;
        QList<RowSource> sortedSources;
        for (const int i : std::as_const(order)) {
            sortedRows.append(rows.at(i));
            sortedSources.append(sources.at(i));
        }
        rows = std::move(sortedRows);
        sources = std::move(sortedSources);
    }
    // One row moved (a reorder, a drag step): when that is all that changed,
    // move it, so the grid animates the displacement; anything else resets.
    bool justMoved = false;
    if (movedFrom >= 0) {
        QList<Row> expected = visibleRows();
        expected.move(movedFrom, movedTo);
        justMoved = rows == expected;
    }
    m_rowSources = std::move(sources);
    if (justMoved) {
        moveRowAt(movedFrom, movedTo);
    } else {
        setRows(rows);
    }
}

bool FavoritesGroupedModel::sortAlphabetically() const
{
    return m_sortAlphabetically;
}

void FavoritesGroupedModel::setSortAlphabetically(bool enabled)
{
    if (m_sortAlphabetically == enabled) {
        return;
    }
    m_sortAlphabetically = enabled;
    rebuildRows();
    Q_EMIT sortAlphabeticallyChanged();
}

FavoritesGroupedModel::Layout FavoritesGroupedModel::moved(const Layout &arrangement, int from, int to) const
{
    // @p arrangement is the one shown: its rows' sources are the shown
    // rows', no second build (review 2026-12-14 second round, C6-DS).
    const QList<RowSource> &sources = m_rowSources;
    if (from < 0 || to < 0 || from >= sources.size() || to >= sources.size() || from == to) {
        return arrangement;
    }
    const RowSource a = sources.at(from);
    const RowSource b = sources.at(to);
    if (m_groupingEnabled && !m_openFolder.isEmpty()) {
        return moveMember(arrangement, m_openFolder, a.member, b.member);
    }
    // A folded-out member (grouping off) is not a top-level entry.
    if (a.member >= 0 || b.member >= 0) {
        return arrangement;
    }
    return moveToken(arrangement, a.token, b.token);
}
