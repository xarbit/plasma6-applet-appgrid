/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include <QSet>
#include <QSortFilterProxyModel>

#include "appfiltermodel.h"

/**
 * @brief Proxy that filters KRunner results already present in AppFilterModel.
 *
 * Hides runner rows that point at the .desktop file of a visible app, so the
 * unified search view doesn't show an app twice. The storage-id cache is
 * rebuilt lazily: app-model changes only mark it dirty, and
 * the O(app-count) rebuild happens at most once, on the next filter pass that
 * actually needs it (skipped entirely when there are no runner rows).
 */
class RunnerFilterModel : public QSortFilterProxyModel
{
    Q_OBJECT
public:
    explicit RunnerFilterModel(QObject *parent = nullptr);
    void setAppModel(AppFilterModel *model);
    void setSourceModel(QAbstractItemModel *model) override;

protected:
    bool filterAcceptsRow(int sourceRow, const QModelIndex &sourceParent) const override;

private:
    void ensureAppSidCache() const;
    void captureSourceRoles();
    [[nodiscard]] QString storageIdFromRow(const QModelIndex &idx) const;

    AppFilterModel *m_appModel = nullptr;
    // Storage ids of the currently-visible apps, for the runner de-dup.
    // Mutable + dirty-flagged so the rebuild is lazy (see ensureAppSidCache).
    mutable QSet<QString> m_appSidCache;
    mutable bool m_appSidCacheDirty = true;
    // Role index of KRunner ResultsModel's "urls" role — captured on
    // setSourceModel so storageIdFromRow doesn't loop roleNames() per
    // call. -1 until a source is attached.
    int m_urlsRole = -1;
};
