/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "frecencyscoring.h"

#include "appactionid.h"
#include "appurl.h"

namespace
{
// Only app resources score (a file/document favourite has no storage id here);
// non-app resources return empty and are skipped by the caller. A jump-list
// action ("applications:<id>?action=<name>") counts for its app: the rows it
// ranks are apps, never actions.
QString storageIdFromResource(const QString &resource)
{
    return resource.startsWith(AppUrl::Scheme) ? AppActionId::parse(resource).storageId : QString();
}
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
        const QString sid = storageIdFromResource(orderedResources.at(r));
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
        const QString sid = storageIdFromResource(resource);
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
