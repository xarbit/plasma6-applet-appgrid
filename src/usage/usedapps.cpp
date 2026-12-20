/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "usage/usedapps.h"

#include "usage/appsquery.h"
#include "usage/frecencyscoring.h"

#include <utility>

namespace
{
// Presence, not ranking: the badge only needs "used at all". Well above any
// real launch history.
constexpr int kUsedLimit = 1000;
}

void UsedApps::setUsed(QSet<QString> next)
{
    if (next != m_used) {
        m_used = std::move(next);
        Q_EMIT usedAppsChanged();
    }
}

UsedAppsProvider::UsedAppsProvider(QObject *parent)
    : UsedApps(parent)
{
    connect(&m_query, &KAStatsResources::changed, this, [this]() {
        setUsed(FrecencyScoring::usedFromResources(m_query.resources()));
    });
    m_query.start(AppsQuery::make(KActivities::Stats::Terms::HighScoredFirst, KActivities::Stats::Terms::Activity::any(), kUsedLimit));
}
