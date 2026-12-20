/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "search/runnerfiltermodel.h"

#include "apps/appactionid.h"
#include "apps/appmodel.h"
#include "search/runnerresults.h"

#include <KRunner/QueryMatch>
#include <KRunner/ResultsModel>

#include <QUrl>

RunnerFilterModel::RunnerFilterModel(QObject *parent)
    : FilterProxyModel(parent)
{
}

void RunnerFilterModel::setAppModel(AppFilterModel *model)
{
    // Replace, not stack: a second call (the same model included) must not
    // leave the old connections behind.
    if (m_appModel) {
        disconnect(m_appModel, nullptr, this, nullptr);
    }
    m_appModel = model;
    m_appSidCacheDirty = true;
    if (!m_appModel) {
        refilter();
        return;
    }
    // App-model changes only mark the sid cache dirty + re-filter; the
    // O(app-count) rebuild is deferred to the next filter pass that needs it
    // (ensureAppSidCache), coalescing the burst of signals one keystroke emits.
    // Queued: one keystroke's burst of app-model signals refilters once, on
    // the next pass - each one refiltered every runner row at once, and the
    // first row rebuilt the O(app) id set every time (review 2026-12-14,
    // B8-DS).
    const auto markDirty = [this]() {
        m_appSidCacheDirty = true;
        if (!m_refilterPending) {
            m_refilterPending = true;
            QMetaObject::invokeMethod(
                this,
                [this]() {
                    m_refilterPending = false;
                    refilter();
                },
                Qt::QueuedConnection);
        }
    };
    connect(m_appModel, &QAbstractItemModel::modelReset, this, markDirty);
    connect(m_appModel, &QAbstractItemModel::layoutChanged, this, markDirty);
    connect(m_appModel, &QAbstractItemModel::rowsInserted, this, markDirty);
    connect(m_appModel, &QAbstractItemModel::rowsRemoved, this, markDirty);
    // Hidden-set + searchShowsHidden control whether KRunner-served
    // hidden apps drop out — same gate AppFilterModel applies on its
    // own rows.
    connect(m_appModel, &AppFilterModel::hiddenAppsChanged, this, &RunnerFilterModel::refilter);
    connect(m_appModel, &AppFilterModel::searchShowsHiddenChanged, this, &RunnerFilterModel::refilter);
    // The rows decided against the old model: decide them again.
    refilter();
}

void RunnerFilterModel::setSourceModel(QAbstractItemModel *model)
{
    QSortFilterProxyModel::setSourceModel(model);
    captureSourceRoles();
}

bool RunnerFilterModel::rowIsAction(int row) const
{
    auto *results = qobject_cast<KRunner::ResultsModel *>(sourceModel());
    if (!results || row < 0 || row >= rowCount()) {
        return false;
    }
    const QModelIndex sourceIdx = mapToSource(index(row, 0));
    return AppActionId::hasAction(results->getQueryMatch(sourceIdx).data().toUrl().toString());
}

void RunnerFilterModel::captureSourceRoles()
{
    if (!sourceModel()) {
        m_urlsRole = -1;
        return;
    }
    m_urlsRole = sourceModel()->roleNames().key(QByteArrayLiteral("urls"), -1);
}

void RunnerFilterModel::ensureAppSidCache() const
{
    if (!m_appSidCacheDirty) {
        return;
    }
    m_appSidCache.clear();
    if (m_appModel) {
        const int n = m_appModel->rowCount();
        m_appSidCache.reserve(n);
        for (int i = 0; i < n; ++i) {
            const auto sid = m_appModel->index(i, 0).data(AppModel::StorageIdRole).toString();
            if (!sid.isEmpty()) {
                m_appSidCache.insert(sid);
            }
        }
    }
    m_appSidCacheDirty = false;
}

QString RunnerFilterModel::storageIdFromRow(const QModelIndex &idx) const
{
    if (m_urlsRole < 0) {
        return {};
    }
    return RunnerResults::runnerStorageId(idx.data(m_urlsRole));
}

bool RunnerFilterModel::filterAcceptsRow(int sourceRow, const QModelIndex &sourceParent) const
{
    if (!m_appModel) {
        return true;
    }

    const auto idx = sourceModel()->index(sourceRow, 0, sourceParent);

    // Dedup against the visible apps so the unified view doesn't show the
    // same app twice (once via AppFilterModel, once via KRunner's services
    // runner). Only rows that point at a .desktop file are an app's copy, and
    // the .desktop file decides: an open window or a file titled like an app
    // stays, and so does another app that shares the name (a Flatpak beside
    // the distro build). The cache is rebuilt lazily on first use after an
    // app-model change.
    const auto sid = storageIdFromRow(idx);
    if (!sid.isEmpty()) {
        ensureAppSidCache();
        if (m_appSidCache.contains(sid)) {
            return false;
        }
    }

    // Hidden-app filter — mirrors AppFilterModel: hidden rows drop out
    // unless searchShowsHidden is on (off by default). Without this,
    // toggling the knob off would still leak hidden apps via the
    // services runner's row for the same .desktop file.
    if (!m_appModel->searchShowsHidden()) {
        if (!sid.isEmpty() && m_appModel->isHidden(sid)) {
            return false;
        }
    }

    return true;
}
