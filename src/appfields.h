/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include <QHash>
#include <QString>
#include <QVariant>
#include <QVariantMap>

/**
 * The one vocabulary for "the fields of an app": the role ids and names
 * every model that shows apps serves them under, and the typed fields a
 * favourite, a recent or a hidden app resolves to (review 2026-12-14 second
 * round, R1-A: five declarations of it, each a subset of the others, and an
 * action's map that put its action id under "storageId").
 */
namespace AppFields
{
/** The app roles. A model's own roles start at NextRole. */
enum Role : int {
    Name = Qt::UserRole + 1,
    IconName,
    GenericName,
    Comment,
    DesktopFile,
    StorageId,
    InstallSource,
    Category, ///< the first category's key
    Categories, ///< the categories' keys (MenuScanner::categoryOf)
    Keywords,
    OutsideMenu,
    MenuPosition,
    CategoryNames, ///< the categories' shown names, for the search
    Folders, ///< every menu folder the app sits in (AppEntry::folders)
    NextRole,
};

/** Every app role under the name QML reads it by. */
[[nodiscard]] QHash<int, QByteArray> roleNames();

/** What an id resolves to (AppResolver, AppFieldsCache). */
struct Fields {
    QString name;
    QString icon;
    QString genericName;
    QString comment;
    QString desktopFile;
    QString installSource;
};

/** The value of @p role for an app of @p fields and @p storageId; an empty
 *  QVariant for a role the fields do not carry. */
[[nodiscard]] QVariant value(const Fields &fields, const QString &storageId, int role);

/** The fields as a map under the roles' names, storageId included. */
[[nodiscard]] QVariantMap toMap(const Fields &fields, const QString &storageId);
}
