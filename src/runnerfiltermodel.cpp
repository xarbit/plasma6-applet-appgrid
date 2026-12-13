/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "runnerfiltermodel.h"

#include "appmodel.h"
#include "pluginhelpers.h"

#include <QFileInfo>
#include <QList>
#include <QUrl>

RunnerFilterModel::RunnerFilterModel(QObject *parent)
    : QSortFilterProxyModel(parent)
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
        invalidate();
        return;
    }
    // App-model changes only mark the sid cache dirty + re-filter; the
    // O(app-count) rebuild is deferred to the next filter pass that needs it
    // (ensureAppSidCache), coalescing the burst of signals one keystroke emits.
    const auto markDirty = [this]() {
        m_appSidCacheDirty = true;
        invalidate();
    };
    connect(m_appModel, &QAbstractItemModel::modelReset, this, markDirty);
    connect(m_appModel, &QAbstractItemModel::layoutChanged, this, markDirty);
    connect(m_appModel, &QAbstractItemModel::rowsInserted, this, markDirty);
    connect(m_appModel, &QAbstractItemModel::rowsRemoved, this, markDirty);
    // Hidden-set + searchShowsHidden control whether KRunner-served
    // hidden apps drop out — same gate AppFilterModel applies on its
    // own rows.
    connect(m_appModel, &AppFilterModel::hiddenAppsChanged, this, &RunnerFilterModel::invalidate);
    connect(m_appModel, &AppFilterModel::searchShowsHiddenChanged, this, &RunnerFilterModel::invalidate);
    // The rows decided against the old model: decide them again.
    invalidate();
}

void RunnerFilterModel::setSourceModel(QAbstractItemModel *model)
{
    QSortFilterProxyModel::setSourceModel(model);
    captureSourceRoles();
}

void RunnerFilterModel::captureSourceRoles()
{
    m_urlsRole = -1;
    if (!sourceModel()) {
        return;
    }
    const auto roles = sourceModel()->roleNames();
    for (auto it = roles.begin(); it != roles.end(); ++it) {
        if (it.value() == QByteArrayLiteral("urls")) {
            m_urlsRole = it.key();
            return;
        }
    }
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
    const QString path = PluginHelpers::desktopPathFromRunnerUrls(idx.data(m_urlsRole));
    return path.isEmpty() ? QString() : PluginHelpers::desktopFileId(path);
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
    // unless searchShowsHidden is on (the default). Without this,
    // toggling the knob off would still leak hidden apps via the
    // services runner's row for the same .desktop file.
    if (!m_appModel->searchShowsHidden()) {
        if (!sid.isEmpty() && m_appModel->isHidden(sid)) {
            return false;
        }
    }

    return true;
}
