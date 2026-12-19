/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "kastatsresources.h"

#include <PlasmaActivities/Stats/Query>
#include <PlasmaActivities/Stats/ResultModel>
#include <QTimer>

namespace KAStats = KActivities::Stats;

KAStatsResources::KAStatsResources(QObject *parent)
    : QObject(parent)
    , m_rereadTimer(new QTimer(this))
{
    // Coalesced: a launch moves, inserts and changes rows in one burst, and
    // each reread walks every row on the GUI thread (review 2026-12-13,
    // B4-MI; 2026-12-14, B7-DS).
    m_rereadTimer->setSingleShot(true);
    m_rereadTimer->setInterval(0);
    connect(m_rereadTimer, &QTimer::timeout, this, &KAStatsResources::reread);
}

KAStatsResources::~KAStatsResources() = default;

void KAStatsResources::start(const KAStats::Query &query)
{
    if (m_model) {
        m_model->deleteLater();
    }
    m_model = new KAStats::ResultModel(query, this);
    const auto schedule = [this]() {
        m_rereadTimer->start();
    };
    connect(m_model, &QAbstractItemModel::modelReset, this, schedule);
    connect(m_model, &QAbstractItemModel::rowsInserted, this, schedule);
    connect(m_model, &QAbstractItemModel::rowsRemoved, this, schedule);
    connect(m_model, &QAbstractItemModel::rowsMoved, this, schedule);
    connect(m_model, &QAbstractItemModel::dataChanged, this, schedule);
    reread();
}

void KAStatsResources::stop()
{
    m_rereadTimer->stop();
    if (m_model) {
        m_model->deleteLater();
        m_model = nullptr;
    }
    if (!m_resources.isEmpty()) {
        m_resources.clear();
        m_uses.clear();
        Q_EMIT changed();
    }
}

void KAStatsResources::forget(const QStringList &gone)
{
    if (m_model && !gone.isEmpty()) {
        m_model->forgetResources(gone);
    }
}

void KAStatsResources::forgetAll()
{
    if (m_model) {
        m_model->forgetAllResources();
    }
}

void KAStatsResources::fetchAll(QAbstractItemModel *model)
{
    while (model->canFetchMore({})) {
        model->fetchMore({});
    }
}

void KAStatsResources::reread()
{
    if (!m_model) {
        return;
    }
    // Every row, not the first batch (a fetch inserts rows: the next reread
    // finds nothing more to fetch).
    fetchAll(m_model);
    QList<FrecencyScoring::Use> next;
    const int rows = m_model->rowCount();
    next.reserve(rows);
    for (int r = 0; r < rows; ++r) {
        const QModelIndex row = m_model->index(r, 0);
        next.append({row.data(KAStats::ResultModel::ResourceRole).toString(),
                     row.data(KAStats::ResultModel::ScoreRole).toDouble(),
                     row.data(KAStats::ResultModel::LastUpdateRole).toLongLong()});
    }
    // A score changes without the order (the top app used again).
    if (next != m_uses) {
        m_uses = std::move(next);
        m_resources.clear();
        m_resources.reserve(rows);
        for (const FrecencyScoring::Use &use : std::as_const(m_uses)) {
            m_resources.append(use.resource);
        }
        Q_EMIT changed();
    }
}
