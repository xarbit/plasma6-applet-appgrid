/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include "apps/appfields.h"
#include "apps/appfieldscache.h"
#include <QtQmlIntegration/qqmlintegration.h>

#include <QAbstractListModel>
#include <QStringList>

/**
 * @brief Source-agnostic base for a grid of app leaves mixed with folder groups.
 *
 * Defines the row contract the QML grid + folder UI bind to and nothing else —
 * no data source, no persistence, no lifecycle. A row is either an @c App leaf
 * (carrying the favourite id the existing launch path already understands) or a
 * @c Folder group (carrying a name + member storageIds for the 2x2 preview).
 *
 * Concrete subclasses own where the rows come from: FavoritesGroupedModel
 * (editable, KAStats-backed, issue #18) and MenuTreeModel (read-only, the app
 * menu's tree). The folder UI never learns which — it only reads this
 * contract and @c editable.
 *
 * An App row also serves the app's fields under the app model's role names
 * (name, iconName, genericName, …), resolved once per id through AppResolver,
 * and a Folder row its first members' icons: the grid shows a row of either
 * model the same way, without looking anything up itself.
 */
class AbstractGroupedModel : public QAbstractListModel
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Owned by the launcher controller")
    // Whether the UI may create / rename / reorder / move against this source:
    // the favourites always; the menu tree while arranging the system
    // categories is on (docs/menu-editing.md).
    Q_PROPERTY(bool editable READ isEditable NOTIFY editableChanged)
    // A reorder by dragging is under way (beginDrag until commit or cancel).
    Q_PROPERTY(bool dragging READ isDragging NOTIFY draggingChanged)
    // Whether a group can hold groups: the menu's can, at any depth; the
    // favourites' are one level.
    Q_PROPERTY(bool nestedGroups READ nestedGroups CONSTANT)

public:
    enum EntryType {
        App = 0,
        Folder = 1,
    };
    Q_ENUM(EntryType)

    enum Roles {
        // An App row's fields, under the one vocabulary (AppFields).
        NameRole = AppFields::Name,
        IconNameRole = AppFields::IconName,
        GenericNameRole = AppFields::GenericName,
        CommentRole = AppFields::Comment,
        DesktopFileRole = AppFields::DesktopFile,
        StorageIdRole = AppFields::StorageId,
        InstallSourceRole = AppFields::InstallSource,
        // The grouped model's own.
        EntryTypeRole = AppFields::NextRole,
        FavoriteIdRole,
        FolderIdRole,
        // A Folder row: the icons of its first members, for the 2x2 preview.
        MemberIconsRole,
        // Qt::DisplayRole carries the app/folder name.
    };

    explicit AbstractGroupedModel(QObject *parent = nullptr);

    [[nodiscard]] int rowCount(const QModelIndex &parent = {}) const override;
    [[nodiscard]] QVariant data(const QModelIndex &index, int role) const override;
    [[nodiscard]] QHash<int, QByteArray> roleNames() const override;

    /** Member storageIds of @p folderId, empty if it is not a folder here. */
    [[nodiscard]] Q_INVOKABLE QStringList folderMembers(const QString &folderId) const;
    /** Display name of @p folderId, empty if it is not a folder here. */
    [[nodiscard]] Q_INVOKABLE QString folderName(const QString &folderId) const;
    /** The folder id that currently contains @p sid, empty if none. */
    // Virtual: the rows shown are only the open level, while a model with a
    // stored layout knows every folder (FavoritesGroupedModel).
    [[nodiscard]] Q_INVOKABLE virtual QString folderOfMember(const QString &sid) const;

    // Row accessors for QML keyboard activation, which has no delegate context to
    // read named roles from.
    [[nodiscard]] Q_INVOKABLE int entryTypeAt(int row) const;
    [[nodiscard]] Q_INVOKABLE QString folderIdAt(int row) const;
    [[nodiscard]] Q_INVOKABLE QString favoriteIdAt(int row) const;
    /** Row of the Folder @p folderId among the visible rows, or -1. */
    [[nodiscard]] Q_INVOKABLE int indexOfFolder(const QString &folderId) const;
    /** Row of the App with @p favoriteId among the visible rows, or -1. */
    [[nodiscard]] Q_INVOKABLE virtual int indexOfApp(const QString &favoriteId) const;

    /** Whether the UI may create/rename/reorder folders against this source. */
    [[nodiscard]] virtual bool isEditable() const
    {
        return false;
    }
    [[nodiscard]] virtual bool isDragging() const
    {
        return false;
    }
    [[nodiscard]] virtual bool nestedGroups() const
    {
        return false;
    }

    // The edits the grid's gestures make (FavoritesReorderArea), the same for
    // every editable grouped model: the favourites' groups and the menu's
    // (docs/menu-editing.md). Read-only, they do nothing.

    /** Start dragging the entry at visible row @p row; false when it cannot move. */
    Q_INVOKABLE virtual bool beginDrag(int row);
    /** The dragged entry to visible row @p row (live, animated). */
    Q_INVOKABLE virtual void dragTo(int row);
    /** The visible row of the dragged entry, or -1. */
    [[nodiscard]] Q_INVOKABLE virtual int dragRow() const;
    /** Keep the dragged entry where it is now. */
    Q_INVOKABLE virtual void commitDrag();
    /** The rows as they were. */
    Q_INVOKABLE virtual void cancelDrag();
    /** One move by the keyboard; whether it moved. */
    Q_INVOKABLE virtual bool moveEntry(int fromRow, int toRow);
    /** @p sid into the group @p folderId. */
    Q_INVOKABLE virtual void addToFolder(const QString &folderId, const QString &sid);
    /** A new group of @p sids, named @p name; its id, or empty. */
    Q_INVOKABLE virtual QString createFolderFromMembers(const QStringList &sids, const QString &name = {});
    /** Whether an app may be put into the group @p folderId (dropped,
     *  moved, copied): not into the menu's "Lost & Found", which keeps only
     *  apps no other group took. */
    [[nodiscard]] Q_INVOKABLE virtual bool acceptsApps(const QString &folderId) const;
    /** The group @p folderId into the group @p intoFolderId (nestedGroups
     *  only); whether it moved. */
    Q_INVOKABLE virtual bool moveFolderInto(const QString &folderId, const QString &intoFolderId);

Q_SIGNALS:
    void editableChanged();
    void draggingChanged();

protected:
    struct Row {
        EntryType type = App;
        QString favoriteId; // App: "applications:<sid>"
        QString folderId; // Folder
        QString name; // Folder name (App rows resolve their own name in QML)
        QStringList members; // Folder members

        bool operator==(const Row &o) const
        {
            return type == o.type && favoriteId == o.favoriteId && folderId == o.folderId && name == o.name && members == o.members;
        }
    };

    /** Replace the visible rows. Subclasses call this after rebuilding. */
    void setRows(const QList<Row> &rows);

    /** Move one visible row, emitting beginMoveRows/endMoveRows so the view can
     *  animate it (rather than the full reset setRows does). Subclasses keep
     *  their own ordering in sync alongside this. */
    void moveRowAt(int from, int to);

    /** The current visible rows. */
    [[nodiscard]] const QList<Row> &visibleRows() const
    {
        return m_rows;
    }

    /** The resolved name of the app favourite @p favoriteId; empty when it
     *  resolves to nothing. */
    [[nodiscard]] QString appName(const QString &favoriteId) const
    {
        return m_resolved.fields(favoriteId).name;
    }

private:
    [[nodiscard]] QStringList memberIcons(const QStringList &members) const;
    // The installed apps changed: resolve again.
    void dropResolved();

    QList<Row> m_rows;
    // App rows' fields, resolved from their ids.
    AppFieldsCache m_resolved;
};
