/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "favoritesfolderlogic.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QSet>
#include <QUuid>

#include <utility>

namespace FavoritesFolderLogic
{
namespace
{
const QLatin1String kAppPrefix("app:");
const QLatin1String kFolderPrefix("folder:");

// Index of the folder with @p id, or -1.
int folderIndex(const QList<Folder> &folders, const QString &id)
{
    for (int i = 0; i < folders.size(); ++i) {
        if (folders.at(i).id == id) {
            return i;
        }
    }
    return -1;
}

// Members deduplicated, preserving first-seen order.
QStringList dedupMembers(const QStringList &members)
{
    QStringList out;
    QSet<QString> seen;
    for (const QString &m : members) {
        if (!m.isEmpty() && !seen.contains(m)) {
            out.append(m);
            seen.insert(m);
        }
    }
    return out;
}
}

QString appToken(const QString &storageId)
{
    return kAppPrefix + storageId;
}

QString folderToken(const QString &folderId)
{
    return kFolderPrefix + folderId;
}

bool isAppToken(const QString &token)
{
    return token.startsWith(kAppPrefix);
}

bool isFolderToken(const QString &token)
{
    return token.startsWith(kFolderPrefix);
}

QString tokenPayload(const QString &token)
{
    if (isAppToken(token)) {
        return token.mid(kAppPrefix.size());
    }
    if (isFolderToken(token)) {
        return token.mid(kFolderPrefix.size());
    }
    return {};
}

Layout normalize(const Layout &in)
{
    Layout out;
    QSet<QString> placed;
    QSet<QString> folderIds;
    // Folders first: membership wins over a top-level token, and the first
    // folder holding an app keeps it.
    for (const Folder &f : in.folders) {
        if (f.id.isEmpty() || folderIds.contains(f.id)) {
            continue;
        }
        Folder folder = f;
        folder.members.clear();
        for (const QString &m : f.members) {
            if (!m.isEmpty() && !placed.contains(m)) {
                folder.members.append(m);
                placed.insert(m);
            }
        }
        out.folders.append(folder);
        folderIds.insert(folder.id);
    }
    QSet<QString> placedFolders;
    for (const QString &tok : in.tokens) {
        const QString payload = tokenPayload(tok);
        if (payload.isEmpty()) {
            continue;
        }
        if (isFolderToken(tok)) {
            if (folderIds.contains(payload) && !placedFolders.contains(payload)) {
                out.tokens.append(tok);
                placedFolders.insert(payload);
            }
        } else if (!placed.contains(payload)) {
            out.tokens.append(tok);
            placed.insert(payload);
        }
    }
    for (const Folder &f : std::as_const(out.folders)) {
        if (!placedFolders.contains(f.id)) {
            out.tokens.append(folderToken(f.id));
        }
    }
    return out;
}

Layout materialize(const Layout &in, const QStringList &favourites)
{
    Layout out = normalize(in);
    QSet<QString> placed;
    for (const Folder &f : out.folders) {
        placed.unite(QSet<QString>(f.members.cbegin(), f.members.cend()));
    }
    for (const QString &tok : out.tokens) {
        if (isAppToken(tok)) {
            placed.insert(tokenPayload(tok));
        }
    }
    for (const QString &sid : favourites) {
        if (!sid.isEmpty() && !placed.contains(sid)) {
            out.tokens.append(appToken(sid));
            placed.insert(sid);
        }
    }
    return out;
}

Layout createFolder(const Layout &in, const QString &id, const QStringList &members, const QString &name)
{
    Layout base = normalize(in);
    if (id.isEmpty() || folderIndex(base.folders, id) >= 0) {
        return base;
    }
    const QStringList unique = dedupMembers(members);
    // The first member that sits at the top level anchors the folder there.
    int anchor = -1;
    for (const QString &m : unique) {
        anchor = base.tokens.indexOf(appToken(m));
        if (anchor >= 0) {
            break;
        }
    }
    Layout out = base;
    // Out of wherever the members were (other folders, the top level).
    for (Folder &f : out.folders) {
        for (const QString &m : unique) {
            f.members.removeAll(m);
        }
    }
    const QString token = folderToken(id);
    if (anchor >= 0) {
        out.tokens.insert(anchor, token);
    } else {
        out.tokens.append(token);
    }
    for (const QString &m : unique) {
        out.tokens.removeAll(appToken(m));
    }
    out.folders.append({id, name, unique, false});
    return normalize(out);
}

Layout dissolveFolder(const Layout &in, const QString &folderId)
{
    const Layout base = normalize(in);
    const int target = folderIndex(base.folders, folderId);
    if (target < 0) {
        return base;
    }
    const QStringList freed = base.folders.at(target).members;
    Layout out;
    for (const Folder &f : base.folders) {
        if (f.id != folderId) {
            out.folders.append(f);
        }
    }
    for (const QString &tok : base.tokens) {
        if (isFolderToken(tok) && tokenPayload(tok) == folderId) {
            for (const QString &m : freed) {
                out.tokens.append(appToken(m));
            }
        } else {
            out.tokens.append(tok);
        }
    }
    return normalize(out);
}

Layout addToFolder(const Layout &in, const QString &folderId, const QString &sid)
{
    Layout out = normalize(in);
    const int target = folderIndex(out.folders, folderId);
    if (target < 0 || sid.isEmpty()) {
        return out;
    }
    for (Folder &f : out.folders) {
        f.members.removeAll(sid);
    }
    out.tokens.removeAll(appToken(sid));
    out.folders[target].members.append(sid);
    return normalize(out);
}

Layout removeFromFolder(const Layout &in, const QString &folderId, const QString &sid)
{
    Layout out = normalize(in);
    const int target = folderIndex(out.folders, folderId);
    if (target < 0 || !out.folders.at(target).members.contains(sid)) {
        return out;
    }
    out.folders[target].members.removeAll(sid);
    const int at = out.tokens.indexOf(folderToken(folderId));
    out.tokens.insert(at + 1, appToken(sid));
    return normalize(out);
}

Layout removeApp(const Layout &in, const QString &sid)
{
    Layout out = normalize(in);
    for (Folder &f : out.folders) {
        f.members.removeAll(sid);
    }
    out.tokens.removeAll(appToken(sid));
    return out;
}

Layout renameFolder(const Layout &in, const QString &folderId, const QString &name)
{
    Layout out = normalize(in);
    const int target = folderIndex(out.folders, folderId);
    if (target >= 0) {
        out.folders[target].name = name;
    }
    return out;
}

Layout setFolderGlobal(const Layout &in, const QString &folderId, bool global)
{
    Layout out = normalize(in);
    const int target = folderIndex(out.folders, folderId);
    if (target >= 0) {
        out.folders[target].global = global;
    }
    return out;
}

Layout moveToken(const Layout &in, int from, int to)
{
    Layout out = normalize(in);
    if (from < 0 || from >= out.tokens.size() || to < 0 || to >= out.tokens.size() || from == to) {
        return out;
    }
    out.tokens.move(from, to);
    return out;
}

Layout moveMember(const Layout &in, const QString &folderId, int from, int to)
{
    Layout out = normalize(in);
    const int target = folderIndex(out.folders, folderId);
    if (target < 0) {
        return out;
    }
    QStringList &members = out.folders[target].members;
    if (from < 0 || from >= members.size() || to < 0 || to >= members.size() || from == to) {
        return out;
    }
    members.move(from, to);
    return out;
}

Layout insertApp(const Layout &in, const QString &sid, int at)
{
    Layout out = removeApp(in, sid);
    if (sid.isEmpty()) {
        return out;
    }
    out.tokens.insert(qBound(0, at, int(out.tokens.size())), appToken(sid));
    return out;
}

QString newFolderId()
{
    return QStringLiteral("f-") + QUuid::createUuid().toString(QUuid::Id128).left(12);
}

QVariantList foldersToVariant(const QList<Folder> &folders)
{
    QVariantList list;
    list.reserve(folders.size());
    for (const Folder &f : folders) {
        QVariantMap map;
        map[QStringLiteral("id")] = f.id;
        map[QStringLiteral("name")] = f.name;
        map[QStringLiteral("members")] = f.members;
        // Only emit when set — old entries without the key read back as local.
        if (f.global) {
            map[QStringLiteral("global")] = true;
        }
        list.append(map);
    }
    return list;
}

QList<Folder> foldersFromVariant(const QVariantList &list)
{
    QList<Folder> folders;
    folders.reserve(list.size());
    for (const QVariant &v : list) {
        const QVariantMap map = v.toMap();
        const QString id = map.value(QStringLiteral("id")).toString();
        if (id.isEmpty()) {
            continue;
        }
        folders.append({id,
                        map.value(QStringLiteral("name")).toString(),
                        map.value(QStringLiteral("members")).toStringList(),
                        map.value(QStringLiteral("global")).toBool()});
    }
    return folders;
}

QStringList foldersToJsonList(const QVariantList &folders)
{
    QStringList list;
    list.reserve(folders.size());
    for (const QVariant &v : folders) {
        const QJsonObject obj = QJsonObject::fromVariantMap(v.toMap());
        list.append(QString::fromUtf8(QJsonDocument(obj).toJson(QJsonDocument::Compact)));
    }
    return list;
}

QVariantList foldersFromJsonList(const QStringList &list)
{
    QVariantList folders;
    folders.reserve(list.size());
    for (const QString &entry : list) {
        const QJsonDocument doc = QJsonDocument::fromJson(entry.toUtf8());
        if (doc.isObject()) {
            folders.append(doc.object().toVariantMap());
        }
    }
    return folders;
}

}
