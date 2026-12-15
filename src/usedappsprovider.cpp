/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "usedappsprovider.h"

#include "appurl.h"
#include "frecencyscoring.h"

#include <PlasmaActivities/Stats/Query>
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
    connect(&m_usage, &KAStatsResources::changed, this, [this]() {
        setUsed(FrecencyScoring::usedFromResources(m_usage.resources()));
    });
    m_usage.start(KAStats::Query(KASTerms::UsedResources) | KASTerms::Agent::any() | KASTerms::Type::any() | KASTerms::Activity::any()
                  | KASTerms::Url::startsWith(AppUrl::Scheme) | KASTerms::Limit(kUsedAppsLimit));
}

UsedAppsProvider::~UsedAppsProvider() = default;
