/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include "apps/appurl.h"

#include <PlasmaActivities/Stats/Query>
#include <PlasmaActivities/Stats/Terms>

namespace AppsQuery
{
/** The apps' resources ("applications:") of every agent and type, in
 *  @p order, in @p activity, at most @p limit: what the usage readers ask
 *  (AppUsageProvider, UsedAppsProvider). Internal: the KActivities headers
 *  stay out of the headers the applets include. */
inline KActivities::Stats::Query make(KActivities::Stats::Terms::Order order, const KActivities::Stats::Terms::Activity &activity, int limit)
{
    namespace Terms = KActivities::Stats::Terms;
    // Seeded with an explicit Query: `Select | Order` has no overload.
    return KActivities::Stats::Query(Terms::UsedResources) | order | Terms::Agent::any() | Terms::Type::any() | activity
        | Terms::Url::startsWith(AppUrl::Scheme) | Terms::Limit(limit);
}
}
