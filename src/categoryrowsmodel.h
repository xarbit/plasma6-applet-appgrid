/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include "appfields.h"
#include "menutree.h"

#include <QAbstractListModel>
#include <QHash>
#include <QList>
#include <QPointer>
#include <QStringList>
#include <QTimer>

/**
 * Pure row layout for the category sections: each category becomes a header
 * row, each of its titled groups (a subfolder, CategoryLayout) a sub-header
 * row, and the items follow in rows of at most @c columns. Rows instead of
 * one block per category let a ListView create (and reuse) only the rows on
 * screen.
 */
namespace CategoryRows
{
enum class Kind {
    Header,
    Subheader,
    Items,
};

struct Row {
    Kind kind = Kind::Header;
    int section = 0;
    // The group within its section (0 for a header).
    int group = 0;
    // First item of the row within its group, and how many items it holds
    // (0 for a header or a sub-header).
    int first = 0;
    int count = 0;
    // Flat index (across all sections) of the row's first item; for a header
    // or a sub-header, of its section's or group's first item.
    int flatIndex = 0;

    bool operator==(const Row &) const = default;
};

/** A group's shape: how many items, and whether it has a sub-header. */
struct GroupShape {
    int size = 0;
    bool titled = false;
};

/** Rows for @p sections of groups, @p columns items per row (at least 1). */
[[nodiscard]] QList<Row> build(const QList<QList<GroupShape>> &sections, int columns);

/** The flat index Up (@p down false) or Down reaches from @p flatIndex in
 *  @p rows: the same column in the previous/next item row - across a header
 *  or sub-header too - clamped to a shorter row. Down from the last row
 *  returns @p flatIndex; Up from the first row returns -1 (the move leaves
 *  the grid). */
[[nodiscard]] int verticalTarget(const QList<Row> &rows, int flatIndex, bool down);
}

/**
 * @brief The category sections: the filtered apps grouped by category, as rows.
 *
 * Groups the source model (AppFilterModel) with CategoryLayout while active -
 * the menu's categories in its order, each in the menu editor's order with
 * its subfolders - and lays them out as header, sub-header and item rows of
 * @c columns apps. The view navigates by flat item index (all sections in
 * order); the lookups below map it to an app, a row or a category.
 */
class CategoryRowsModel : public QAbstractListModel
{
    Q_OBJECT
    // Only an active model groups the source; an inactive one is empty, so a
    // hidden view holds no rows.
    Q_PROPERTY(bool active READ isActive WRITE setActive NOTIFY activeChanged)
    Q_PROPERTY(int columns READ columns WRITE setColumns NOTIFY columnsChanged)
    Q_PROPERTY(int itemCount READ itemCount NOTIFY sectionsChanged)

public:
    enum Roles {
        // A header row (the category title) rather than a row of items: typed
        // bools, so QML and C++ share no spelled-out kind names.
        IsHeaderRole = Qt::UserRole + 1,
        IsSubheaderRole,
        CategoryRole,
        // A sub-header's subfolder: its name and menu path.
        TitleRole,
        FolderRole,
        SectionRole,
        // A row of apps: the flat index of its first, and how many it holds
        // (appAt() gives each).
        FirstIndexRole,
        CellsRole,
    };

    explicit CategoryRowsModel(QObject *parent = nullptr);

    [[nodiscard]] int rowCount(const QModelIndex &parent = {}) const override;
    [[nodiscard]] QVariant data(const QModelIndex &index, int role) const override;
    [[nodiscard]] QHash<int, QByteArray> roleNames() const override;

    /** The apps to group; changes to it regroup on the next event-loop turn. */
    void setSourceModel(QAbstractItemModel *source);
    /** The menu the sections follow: its categories in its order
     *  (AppModel::categories) and its folders in its order, which name and
     *  place the subfolders (AppModel::menuFolders). Without categories,
     *  every category as first met. */
    void setMenu(const QStringList &categories, const QList<MenuTree::RawFolder> &folders);

    [[nodiscard]] bool isActive() const;
    void setActive(bool active);
    [[nodiscard]] int columns() const;
    void setColumns(int count);
    [[nodiscard]] int itemCount() const;

    /** The app at @p flatIndex, or an empty one (proxyIndex -1). */
    Q_INVOKABLE AppFields::Item appAt(int flatIndex) const;
    /** The sub-section the app at @p flatIndex is shown in: its folder's
     *  menu path - empty for the category's own apps, or none there. */
    Q_INVOKABLE QString folderAt(int flatIndex) const;
    /** The storage id of the app at @p flatIndex, or an empty string. */
    Q_INVOKABLE QString storageIdAt(int flatIndex) const;
    /** The source row of the app at @p flatIndex, or -1. */
    Q_INVOKABLE int proxyIndexAt(int flatIndex) const;
    /** The row holding the item at @p flatIndex, or -1. */
    Q_INVOKABLE int rowForFlatIndex(int flatIndex) const;
    /** The header row of @p category, or -1. */
    Q_INVOKABLE int rowForCategory(const QString &category) const;
    /** The category the row at @p row belongs to, or an empty string. */
    Q_INVOKABLE QString categoryAt(int row) const;
    /** The flat index of the first item in @p category, or -1. */
    Q_INVOKABLE int flatIndexOfCategory(const QString &category) const;
    /** Up/Down from @p flatIndex by rows, see CategoryRows::verticalTarget. */
    Q_INVOKABLE int verticalTarget(int flatIndex, bool down) const;

Q_SIGNALS:
    void activeChanged();
    void columnsChanged();
    /** The grouping changed (not just the column count). */
    void sectionsChanged();

private:
    // One group of items: a category's own apps, or one subfolder's.
    struct GroupData {
        int section = 0;
        QString folder;
        QString title;
        QList<AppFields::Item> items;

        bool operator==(const GroupData &) const = default;
    };

    void refresh();
    void setGroups(QStringList categories, QList<GroupData> groups);
    // The group holding the item at @p flatIndex, or -1.
    [[nodiscard]] int groupAt(int flatIndex) const;
    void rebuildRows();

    QPointer<QAbstractItemModel> m_source;
    QTimer m_refreshTimer;
    bool m_active = false;
    int m_columns = 1;
    QStringList m_menuCategories;
    QList<MenuTree::RawFolder> m_menuFolders;
    // Each folder's name, by its menu path: the sub-headers' titles.
    QHash<QString, QString> m_folderNames;
    QStringList m_categories;
    QList<GroupData> m_groups;
    // Per section, its first group in m_groups; per group, its first item.
    QList<int> m_sectionGroups;
    QList<int> m_groupStarts;
    int m_itemCount = 0;
    QList<CategoryRows::Row> m_rows;
};
