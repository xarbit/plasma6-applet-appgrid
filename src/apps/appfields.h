/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include <QHash>
#include <QModelIndex>
#include <QObject>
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
    Categories, ///< the categories' keys (MenuScanner::categoryOf)
    Keywords,
    OutsideMenu,
    MenuPositions,
    CategoryNames, ///< the categories' shown names, for the search
    Folders, ///< every menu folder the app sits in (AppEntry::folders)
    SearchTerms, ///< untranslated words, found like keywords (AppEntry::searchTerms)
    RelatedTerms, ///< words of the same kind of app, found last (AppEntry::relatedTerms)
    KindTerms, ///< its kinds' words, found like its generic name (AppEntry::kindTerms)
    Native, ///< made for the running desktop (AppEntry::native)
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

    bool operator==(const Fields &) const = default;
};

/** The fields of the app at @p index, read from its roles. */
[[nodiscard]] Fields fieldsAt(const QModelIndex &index);

/**
 * An app as a grid cell shows it: its fields, its id and its row in the model
 * it came from. A value QML reads by property (app.name, app.proxyIndex), in
 * place of a map of strings.
 */
struct Item {
    Q_GADGET
    Q_PROPERTY(QString storageId MEMBER storageId)
    Q_PROPERTY(int proxyIndex MEMBER proxyIndex)
    Q_PROPERTY(QString name READ name)
    Q_PROPERTY(QString iconName READ iconName)
    Q_PROPERTY(QString comment READ comment)
    Q_PROPERTY(QString desktopFile READ desktopFile)
    Q_PROPERTY(QString installSource READ installSource)

public:
    Fields fields;
    QString storageId;
    int proxyIndex = -1;

    [[nodiscard]] QString name() const
    {
        return fields.name;
    }
    [[nodiscard]] QString iconName() const
    {
        return fields.icon;
    }
    [[nodiscard]] QString comment() const
    {
        return fields.comment;
    }
    [[nodiscard]] QString desktopFile() const
    {
        return fields.desktopFile;
    }
    [[nodiscard]] QString installSource() const
    {
        return fields.installSource;
    }

    /** The app at @p index; its row is the proxyIndex. */
    [[nodiscard]] static Item at(const QModelIndex &index);

    bool operator==(const Item &) const = default;
};

/** The value of @p role for an app of @p fields and @p storageId; an empty
 *  QVariant for a role the fields do not carry. */
[[nodiscard]] QVariant value(const Fields &fields, const QString &storageId, int role);

/** The fields as a map under the roles' names, storageId included. */
[[nodiscard]] QVariantMap toMap(const Fields &fields, const QString &storageId);
}
