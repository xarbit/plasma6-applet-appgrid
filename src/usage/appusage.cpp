/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "usage/appusage.h"

#include "apps/appactionid.h"
#include "usage/appsquery.h"
#include "usage/frecencyscoring.h"

#include <PlasmaActivities/Stats/Query>
#include <PlasmaActivities/Stats/ResultSet>
#include <PlasmaActivities/Stats/Terms>

#include <utility>

namespace KAStats = KActivities::Stats;
namespace KASTerms = KActivities::Stats::Terms;

namespace
{
// Enough to rank every app anyone launches; the rest tie at no use.
constexpr int kScoredLimit = 200;
// More than the row shows (30 at most): some are hidden, gone or favourites.
constexpr int kRecentLimit = 100;
}

// Nothing to read or forget in a plain AppUsage: AppUsageProvider's job.
void AppUsage::refresh()
{
}

void AppUsage::forget(const QString &)
{
}

void AppUsage::forgetAll()
{
}

void AppUsage::setScores(QHash<QString, int> next)
{
    if (next != m_scores) {
        m_scores = std::move(next);
        Q_EMIT scoresChanged();
    }
}

void AppUsage::setRecent(QStringList next)
{
    if (next != m_recent) {
        m_recent = std::move(next);
        m_recentSet = QSet<QString>(m_recent.cbegin(), m_recent.cend());
        Q_EMIT recentChanged();
    }
}

AppUsageProvider::AppUsageProvider(bool scoped)
    : m_scoped(scoped)
{
    connect(&m_recentQuery, &KAStatsResources::changed, this, [this]() {
        setRecent(FrecencyScoring::recentFromResources(m_recentQuery.resources()));
    });
    restartScoped();
}

AppUsageProvider::~AppUsageProvider() = default;

void AppUsageProvider::setActivityScoped(bool scoped)
{
    if (scoped == m_scoped) {
        return;
    }
    m_scoped = scoped;
    restartScoped();
}

void AppUsageProvider::restartScoped()
{
    const KASTerms::Activity activity = m_scoped ? KASTerms::Activity::current() : KASTerms::Activity::any();
    m_recentQuery.start(AppsQuery::make(KASTerms::RecentlyUsedFirst, activity, kRecentLimit));
    readScores();
}

void AppUsageProvider::refresh()
{
    readScores();
}

void AppUsageProvider::readScores()
{
    // One SQL query on kactivitymanagerd's database: the score summed over
    // every agent, as stored.
    const KASTerms::Activity activity = m_scoped ? KASTerms::Activity::current() : KASTerms::Activity::any();
    QList<FrecencyScoring::Use> uses;
    for (const KAStats::ResultSet::Result &result : KAStats::ResultSet(AppsQuery::make(KASTerms::HighScoredFirst, activity, kScoredLimit))) {
        uses.append({result.resource(), result.score(), static_cast<qint64>(result.lastUpdate())});
    }
    m_scoredResources = FrecencyScoring::byScoreNow(std::move(uses));
    setScores(FrecencyScoring::scoresFromResources(m_scoredResources));
}

void AppUsageProvider::forget(const QString &storageId)
{
    // Every resource that is this app: either spelling, and its jump-list
    // actions - in the scope the lists show.
    const QString other = FrecencyScoring::otherKdeSpelling(storageId);
    QStringList resources;
    for (const QString &resource : m_scoredResources + m_recentQuery.resources()) {
        const QString sid = AppActionId::parse(resource).storageId;
        if ((sid == storageId || sid == other) && !resources.contains(resource)) {
            resources.append(resource);
        }
    }
    m_recentQuery.forget(resources);
}

void AppUsageProvider::forgetAll()
{
    m_recentQuery.forgetAll();
}
