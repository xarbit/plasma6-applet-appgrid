/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "usage/frecencyscoring.h"

#include "apps/appactionid.h"
#include "apps/appurl.h"

#include <algorithm>
#include <cmath>

QString FrecencyScoring::appIdOf(const QString &resource)
{
    if (!resource.startsWith(AppUrl::Scheme)) {
        return {};
    }
    // The app, without its jump-list action, spelt as the favourites spell
    // it (AppUrl::stripScheme): an app by the path of its .desktop file keeps
    // the scheme - bare, the path is the document there.
    const QString app = AppActionId::parse(resource).storageId;
    return AppUrl::stripScheme(AppUrl::Scheme + app);
}

QStringList FrecencyScoring::byScoreNow(QList<Use> uses)
{
    // score * e^(-(now - lastUpdate) / T) ranks as log(score) + lastUpdate / T:
    // "now" drops out. T as kactivitymanagerd decays: 32 days.
    constexpr double kDecaySeconds = 32.0 * 24 * 60 * 60;
    // A score of 0 is a use kamd has not counted yet: it scores a launch
    // late, and loses the first of a new row (agent and app) - an app's
    // first launch ranked below every used one. Counted as kamd means to: 1.
    const auto scoreNow = [](const Use &use) {
        return std::log(use.score > 0 ? use.score : 1.0) + static_cast<double>(use.lastUpdate) / kDecaySeconds;
    };
    std::stable_sort(uses.begin(), uses.end(), [&scoreNow](const Use &left, const Use &right) {
        return scoreNow(left) > scoreNow(right);
    });
    QStringList out;
    out.reserve(uses.size());
    for (const Use &use : std::as_const(uses)) {
        out.append(use.resource);
    }
    return out;
}

QString FrecencyScoring::otherKdeSpelling(const QString &storageId)
{
    static const QLatin1String kdePrefix("org.kde.");
    return storageId.startsWith(kdePrefix) ? storageId.mid(kdePrefix.size()) : kdePrefix + storageId;
}

QHash<QString, int> FrecencyScoring::scoresFromResources(const QStringList &orderedResources)
{
    const int rows = orderedResources.size();
    QHash<QString, int> scores;
    scores.reserve(static_cast<qsizetype>(rows) * 2);
    // Insert keyed by `key`, but never demote an existing higher score (matters
    // when two distinct apps collide on the normalised form).
    const auto add = [&scores](const QString &key, int score) {
        if (key.isEmpty()) {
            return;
        }
        const auto it = scores.find(key);
        if (it == scores.end() || it.value() < score) {
            scores.insert(key, score);
        }
    };
    for (int r = 0; r < rows; ++r) {
        const QString sid = FrecencyScoring::appIdOf(orderedResources.at(r));
        if (sid.isEmpty()) {
            continue;
        }
        // Rank-based score (top row = `rows`, last row = 1).
        const int score = rows - r;
        add(sid, score);
        // Same app, two common .desktop id shapes: index both.
        add(otherKdeSpelling(sid), score);
    }
    return scores;
}

QStringList FrecencyScoring::recentFromResources(const QStringList &orderedResources)
{
    QStringList recent;
    QSet<QString> seen;
    for (const QString &resource : orderedResources) {
        const QString sid = FrecencyScoring::appIdOf(resource);
        if (sid.isEmpty() || seen.contains(sid) || seen.contains(otherKdeSpelling(sid))) {
            continue;
        }
        seen.insert(sid);
        recent.append(sid);
    }
    return recent;
}

QSet<QString> FrecencyScoring::usedFromResources(const QStringList &resources)
{
    QSet<QString> used;
    used.reserve(resources.size() * 2);
    for (const QString &resource : resources) {
        const QString sid = AppActionId::parse(resource).storageId;
        if (sid.isEmpty()) {
            continue;
        }
        used.insert(sid);
        used.insert(otherKdeSpelling(sid));
    }
    return used;
}
