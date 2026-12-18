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

namespace
{
// How long an add waits to be listed by KActivities: it lands well within a
// second when the write works.
constexpr int kPendingExpiryMs = 5000;
}

FavoritesGroupedModel::FavoritesGroupedModel(QObject *parent)
    : AbstractGroupedModel(parent)
{
    m_pendingExpiry.setSingleShot(true);
    m_pendingExpiry.setInterval(kPendingExpiryMs);
    connect(&m_pendingExpiry, &QTimer::timeout, this, [this] {
        if (!m_pending.isEmpty()) {
            m_pending.clear();
            rebuildRows();
        }
    });
}

void FavoritesGroupedModel::markPending(const QString &sid)
{
    m_pending.insert(sid);
    m_pendingExpiry.start();
}

// --- Inputs ---

void FavoritesGroupedModel::setMenuIdResolver(FavoriteId::MenuIdResolver resolver)
{
    m_menuIdOf = std::move(resolver);
}

QString FavoritesGroupedModel::canonicalId(const QString &sid) const
{
    static const FavoriteId::MenuIdResolver none = [](const QString &) {
        return QString();
    };
    return AppUrl::stripScheme(FavoriteId::normalized(sid, m_menuIdOf ? m_menuIdOf : none));
}

FavoritesGroupedModel::Layout FavoritesGroupedModel::canonical(const Layout &arrangement) const
{
    Layout out = arrangement;
    for (FavoritesFolderLogic::Folder &f : out.folders) {
        for (QString &member : f.members) {
            member = canonicalId(member);
        }
    }
    for (QString &token : out.tokens) {
        if (!isFolderToken(token)) {
            token = appToken(canonicalId(tokenPayload(token)));
        }
    }
    return out;
}

void FavoritesGroupedModel::setStoredLayout(const Layout &arrangement)
{
    // One spelling per favourite; two of one stored become one entry (the
    // first folder keeps it, normalize()).
    const Layout next = normalize(canonical(arrangement));
    if (next == m_layout) {
        return;
    }
    // Another launcher's save, or the load: the arrangement to show. A drag in
    // progress keeps its own copy until it ends.
    m_layout = next;
    rebuildRows();
    Q_EMIT foldersChanged();
}

void FavoritesGroupedModel::setFavorites(const QStringList &favorites)
{
    if (m_favoritesKnown && favorites == m_rawFavorites) {
        return;
    }
    m_rawFavorites = favorites;
    m_favoritesKnown = true;
    m_favorites.clear();
    for (const QString &favorite : favorites) {
        m_favorites.append(canonicalId(favorite));
    }
    m_favoriteSet = QSet<QString>(m_favorites.cbegin(), m_favorites.cend());
    // Pending adds KActivities now lists are favourites like any other.
    for (auto it = m_pending.begin(); it != m_pending.end();) {
        it = m_favoriteSet.contains(*it) ? m_pending.erase(it) : std::next(it);
    }
    // The layout is untouched: only which of its apps show changes.
    rebuildRows();
}

QVariantList FavoritesGroupedModel::favoriteFolders() const
{
    QList<FavoritesFolderLogic::Folder> ordered;
    for (const QString &token : m_layout.tokens) {
        const int idx = isFolderToken(token) ? folderIndex(m_layout, tokenPayload(token)) : -1;
        if (idx >= 0) {
            ordered.append(m_layout.folders.at(idx));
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
    const int idx = folderIndex(m_layout, m_openFolder);
    return idx >= 0 ? m_layout.folders.at(idx).name : QString();
}

int FavoritesGroupedModel::indexOfApp(const QString &favoriteId) const
{
    return AbstractGroupedModel::indexOfApp(AppUrl::toFavoriteId(canonicalId(favoriteId)));
}

QString FavoritesGroupedModel::folderOfMember(const QString &sid) const
{
    // In the one spelling the layout and the favourites have (#243).
    const QString one = canonicalId(sid);
    if (!isShown(one)) {
        return {};
    }
    for (const FavoritesFolderLogic::Folder &folder : m_layout.folders) {
        if (folder.members.contains(one)) {
            return folder.id;
        }
    }
    return {};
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
    QSet<QString> hidden(storageIds.cbegin(), storageIds.cend());
    if (hidden == m_hidden) {
        return;
    }
    m_hidden = std::move(hidden);
    // The layout is untouched: only which of its apps show changes.
    rebuildRows();
}

// --- User edits ---

FavoritesGroupedModel::Layout FavoritesGroupedModel::seen() const
{
    return materialize(m_layout, m_favorites);
}

void FavoritesGroupedModel::edit(const Layout &next)
{
    const Layout normalized = normalize(next);
    const bool changed = normalized != m_layout;
    m_layout = normalized;
    rebuildRows();
    if (changed) {
        Q_EMIT layoutEdited();
        Q_EMIT foldersChanged();
    }
}

QString FavoritesGroupedModel::createFolderFromMembers(const QStringList &sids, const QString &name)
{
    // In the one spelling the layout and the favourites have (#243).
    QStringList members;
    for (const QString &sid : sids) {
        members.append(canonicalId(sid));
    }
    for (const QString &sid : std::as_const(members)) {
        if (!sid.isEmpty() && m_favoritesKnown && !m_favoriteSet.contains(sid)) {
            markPending(sid);
        }
    }
    const QString id = newFolderId();
    // Folders do not nest: a new folder is a top-level one, even made from
    // inside a folder ("Add to Folder > New Folder" on a member). Show the
    // level it is on, or it was made out of sight - the member just left the
    // open folder (QA 2026-12-14, QA3).
    const bool leaveFolder = !m_openFolder.isEmpty();
    if (leaveFolder) {
        m_openFolder.clear();
    }
    edit(createFolder(seen(), id, members, name));
    if (leaveFolder) {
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
    // In the one spelling the layout and the favourites have (#243).
    const QString one = canonicalId(sid);
    if (folderIndex(m_layout, folderId) < 0 || one.isEmpty()) {
        return;
    }
    if (m_favoritesKnown && !m_favoriteSet.contains(one)) {
        markPending(one);
    }
    edit(FavoritesFolderLogic::addToFolder(seen(), folderId, one));
}

void FavoritesGroupedModel::removeFromFolder(const QString &folderId, const QString &sid)
{
    // In the one spelling the layout and the favourites have (#243).
    const QString one = canonicalId(sid);
    edit(FavoritesFolderLogic::removeFromFolder(seen(), folderId, one));
}

void FavoritesGroupedModel::forgetApp(const QString &sid)
{
    // In the one spelling the layout and the favourites have (#243).
    const QString one = canonicalId(sid);
    m_pending.remove(one);
    edit(removeApp(seen(), one));
}

void FavoritesGroupedModel::renameFolder(const QString &folderId, const QString &name)
{
    edit(FavoritesFolderLogic::renameFolder(seen(), folderId, name));
}

void FavoritesGroupedModel::setFolderGlobal(const QString &folderId, bool global)
{
    edit(FavoritesFolderLogic::setFolderGlobal(seen(), folderId, global));
}

bool FavoritesGroupedModel::isFolderGlobal(const QString &folderId) const
{
    const int idx = folderIndex(m_layout, folderId);
    return idx >= 0 && m_layout.folders.at(idx).global;
}

void FavoritesGroupedModel::ungroupFolder(const QString &folderId)
{
    edit(dissolveFolder(seen(), folderId));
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
    m_layout = normalize(next);
    rebuildRows(fromRow, toRow);
    Q_EMIT layoutEdited();
    Q_EMIT foldersChanged();
    return true;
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
    // In the one spelling the layout and the favourites have (#243).
    const QString one = canonicalId(sid);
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
    if (session.isNew && m_favoritesKnown && !m_favoriteSet.contains(session.sid)) {
        markPending(session.sid);
    }
    Q_EMIT draggingChanged();
    edit(session.preview);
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
    if (!m_hidden.isEmpty() && m_hidden.contains(AppActionId::parse(sid).storageId)) {
        return false;
    }
    return !m_favoritesKnown || m_favoriteSet.contains(sid) || m_pending.contains(sid);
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
        std::stable_sort(order.begin(), order.end(), [&names](int a, int b) {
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
