/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include <QString>
#include <QStringList>
#include <QVariantList>

/**
 * Pure, QObject-free logic for the favourites folder layer (issue #18).
 *
 * The layout is the user's arrangement of favourites: a top-level order of
 * tokens ("app:<storageId>" / "folder:<id>") and the folder definitions. It is
 * the user's intent and nothing else changes it: KActivities decides which apps
 * ARE favourites, and the grouped model shows the layout filtered to those
 * (FavoritesGroupedModel::buildRows). A favourites list arriving - in batches
 * after a start, or changed by Kickoff - never rewrites the layout, so it can
 * neither lose a place nor need repairing.
 *
 * Every function here is a value transform - no model, no I/O - and every
 * mutation returns a normalize()d layout.
 */
namespace FavoritesFolderLogic
{

struct Folder {
    QString id;
    QString name;
    QStringList members; // ordered bare storageIds
    bool global = false; // shown in every activity, not just the current one

    bool operator==(const Folder &o) const
    {
        return id == o.id && name == o.name && members == o.members && global == o.global;
    }
};

struct Layout {
    QList<Folder> folders;
    QStringList tokens; // top-level order of "app:<sid>" / "folder:<id>"

    bool operator==(const Layout &o) const
    {
        return folders == o.folders && tokens == o.tokens;
    }
};

/** Index of the folder with @p id in @p layout, or -1. */
[[nodiscard]] int folderIndex(const Layout &layout, const QString &id);

// Token helpers.
[[nodiscard]] QString appToken(const QString &storageId);
[[nodiscard]] QString folderToken(const QString &folderId);
[[nodiscard]] bool isAppToken(const QString &token);
[[nodiscard]] bool isFolderToken(const QString &token);
[[nodiscard]] QString tokenPayload(const QString &token); // sid or folder id

/**
 * The structural rules, independent of which apps are favourites: every app
 * sits in one place only (the first folder holding it, else its first
 * top-level token), every folder has exactly one token (missing ones are
 * appended), tokens of unknown folders and empty or unknown tokens go.
 * Idempotent.
 */
[[nodiscard]] Layout normalize(const Layout &in);

/**
 * @p in with the favourites it does not place yet appended as top-level apps,
 * in @p favourites order - what the grid shows them as. Called before a user
 * edit, so the edit applies to the arrangement the user sees.
 */
[[nodiscard]] Layout materialize(const Layout &in, const QStringList &favourites);

// User edits. An unknown folder or an out-of-range index returns @p in
// (normalized) unchanged.

/** A new folder @p id holding @p members, at the first member's place (at the
 *  end when it has none, or none of them is placed at the top level). */
[[nodiscard]] Layout createFolder(const Layout &in, const QString &id, const QStringList &members, const QString &name);
/** Move @p sid into @p folderId (out of wherever it was). */
[[nodiscard]] Layout addToFolder(const Layout &in, const QString &folderId, const QString &sid);
/** Take @p sid out of @p folderId; it returns to the top level just after the
 *  folder. */
[[nodiscard]] Layout removeFromFolder(const Layout &in, const QString &folderId, const QString &sid);
/** Take @p sid out of the layout entirely (it is no longer a favourite). */
[[nodiscard]] Layout removeApp(const Layout &in, const QString &sid);
[[nodiscard]] Layout renameFolder(const Layout &in, const QString &folderId, const QString &name);
// Mark a folder shown in every activity (global) or only the current one.
[[nodiscard]] Layout setFolderGlobal(const Layout &in, const QString &folderId, bool global);
/** Dissolve a folder: its members take its place as top-level apps. */
[[nodiscard]] Layout dissolveFolder(const Layout &in, const QString &folderId);
/** Move the top-level token at @p from to index @p to. */
[[nodiscard]] Layout moveToken(const Layout &in, int from, int to);
/** Move member @p from of @p folderId to index @p to. */
[[nodiscard]] Layout moveMember(const Layout &in, const QString &folderId, int from, int to);
/** Place @p sid at top-level index @p at (clamped; out of anywhere else first). */
[[nodiscard]] Layout insertApp(const Layout &in, const QString &sid, int at);

/** A folder id no other process picks at the same time ("f-" + random). */
[[nodiscard]] QString newFolderId();

// The folders as QML reads them: a list of {id, name, members, global} maps.
[[nodiscard]] QVariantList foldersToVariant(const QList<Folder> &folders);
[[nodiscard]] QList<Folder> foldersFromVariant(const QVariantList &list);
// The pre-release on-disk form, one compact-JSON object per StringList entry:
// read once, by the store's migration.
[[nodiscard]] QVariantList foldersFromJsonList(const QStringList &list);

}
