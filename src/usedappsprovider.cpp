/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "usedappsprovider.h"

#include "appactionid.h"
#include "appurl.h"
#include "frecencyscoring.h"

#include <PlasmaActivities/Stats/Query>
#include <PlasmaActivities/Stats/ResultModel>
#include <PlasmaActivities/Stats/Terms>

#include <utility>

namespace KAStats = KActivities::Stats;
namespace KASTerms = KActivities::Stats::Terms;

namespace
{
// Presence, not ranking — the badge only needs "has this been used at all".
// Well above any real launch history.
constexpr int kUsedAppsLimit = 1000;
}

void UsedApps::setUsed(QSet<QString> used)
{
    if (used != m_used) {
        m_used = std::move(used);
        Q_EMIT usedAppsChanged();
    }
}

UsedAppsProvider::UsedAppsProvider(QObject *parent)
    : UsedApps(parent)
{
    const auto query = KAStats::Query(KASTerms::UsedResources) | KASTerms::Agent::any() | KASTerms::Type::any() | KASTerms::Activity::any()
        | KASTerms::Url::startsWith(AppUrl::Scheme) | KASTerms::Limit(kUsedAppsLimit);

    m_model = new KAStats::ResultModel(query, this);
    // Coalesced: each signal walked up to kUsedAppsLimit rows, uncoalesced,
    // on the thread that also runs plasmashell's UI (review 2026-12-14,
    // B7-DS).
    m_rebuildTimer = new QTimer(this);
    m_rebuildTimer->setSingleShot(true);
    m_rebuildTimer->setInterval(0);
    connect(m_rebuildTimer, &QTimer::timeout, this, &UsedAppsProvider::rebuild);
    const auto schedule = [this]() {
        m_rebuildTimer->start();
    };
    connect(m_model, &QAbstractItemModel::modelReset, this, schedule);
    connect(m_model, &QAbstractItemModel::rowsInserted, this, schedule);
    connect(m_model, &QAbstractItemModel::rowsRemoved, this, schedule);
    rebuild();
}

UsedAppsProvider::~UsedAppsProvider() = default;

void UsedAppsProvider::rebuild()
{
    QSet<QString> next;
    const int rows = m_model->rowCount();
    next.reserve(rows);
    for (int r = 0; r < rows; ++r) {
        // An action launch (foo.desktop?action=x) still counts the base app as used.
        const QString sid = AppActionId::parse(m_model->index(r, 0).data(KAStats::ResultModel::ResourceRole).toString()).storageId;
        if (sid.isEmpty()) {
            continue;
        }
        next.insert(sid);
        // Same app, two common .desktop id shapes, as the scores index them.
        next.insert(FrecencyScoring::otherKdeSpelling(sid));
    }
    setUsed(std::move(next));
}
