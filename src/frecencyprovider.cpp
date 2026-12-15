/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "frecencyprovider.h"

#include "appgrid_frecency_debug.h"

#include "appurl.h"
#include "frecencyscoring.h"

#include <PlasmaActivities/Stats/Query>
#include <PlasmaActivities/Stats/Terms>

#include <algorithm>

namespace KAStats = KActivities::Stats;
namespace KASTerms = KActivities::Stats::Terms;

namespace
{
// Cap how many top-frecent apps we track. The ranking only needs enough rows
// to win tiebreaks among search hits, not the full launch history.
constexpr int kFrecencyLimit = 200;
}

FrecencyProvider::FrecencyProvider(QObject *parent)
    : QObject(parent)
{
    connect(&m_usage, &KAStatsResources::changed, this, &FrecencyProvider::rescore);
}

FrecencyProvider::~FrecencyProvider() = default;

void FrecencyProvider::setEnabled(bool enabled)
{
    if (m_enabled == enabled) {
        return;
    }
    m_enabled = enabled;
    if (!enabled) {
        m_usage.stop();
        return;
    }
    // Seed the chain with an explicit Query - the `Select | Order` overload
    // is not provided, so we cannot start the chain with two bare enums.
    m_usage.start(KAStats::Query(KASTerms::UsedResources) | KASTerms::HighScoredFirst | KASTerms::Agent::any() | KASTerms::Type::any()
                  | KASTerms::Activity::any() | KASTerms::Url::startsWith(AppUrl::Scheme) | KASTerms::Limit(kFrecencyLimit));
}

void FrecencyProvider::rescore()
{
    const QHash<QString, int> next = FrecencyScoring::scoresFromResources(m_usage.resources());
    if (next == m_scores) {
        return;
    }
    m_scores = next;
    if (APPGRID_FRECENCY().isDebugEnabled()) {
        QStringList sample = m_scores.keys();
        std::sort(sample.begin(), sample.end());
        if (sample.size() > 10) {
            sample = sample.mid(0, 10);
        }
        qCDebug(APPGRID_FRECENCY) << "scores populated:" << m_scores.size() << "keys; sample:" << sample;
    }
    Q_EMIT scoresChanged();
}
