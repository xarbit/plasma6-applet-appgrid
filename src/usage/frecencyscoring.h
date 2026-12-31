/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include <QHash>
#include <QList>
#include <QSet>
#include <QString>
#include <QStringList>

/**
 * Pure reading of KActivities resources for AppUsageProvider, kept free of
 * KActivities so it can be unit-tested without a live KAStats database: the
 * ordered lists of "applications:" resource URIs it queries become a
 * storageId → rank map, the recent apps and the set of used apps.
 */
namespace FrecencyScoring
{
/** One row of a scored KActivities query: its resource, its stored score and
 *  when that score was last brought up to date (seconds since the epoch). */
struct Use {
    QString resource;
    double score = 0;
    qint64 lastUpdate = 0;
    bool operator==(const Use &) const = default;
};

/**
 * The resources of @p uses, best first by their score as of one common time.
 * kactivitymanagerd decays a score (e^(-days/32)) only when that resource is
 * used again, and KAStats sorts by the stored value (its own TODO): an app not
 * used for weeks keeps the score it had then, and the app just launched -
 * decayed to now, plus one - falls below it. Compared here as if all were
 * decayed to now; the order needs no clock, decay being the same factor for
 * all. A resource KAStats sums over agents counts as of its latest update;
 * one with no score yet counts as one use then.
 */
[[nodiscard]] QStringList byScoreNow(QList<Use> uses);

/**
 * Rank-score an ordered (best-first) list of "applications:<id>" resource URIs.
 * The top row scores `count`, the last scores 1 — stable ordering even as the
 * absolute KAStats scores drift. Each app is indexed under both its "org.kde."
 * and bare spelling (different launchers/eras store e.g. konsole either way),
 * and a higher score is never demoted when two resources normalise to the same
 * key. Resources without the applications: prefix are skipped.
 */
[[nodiscard]] QHash<QString, int> scoresFromResources(const QStringList &orderedResources);

/** The app a KActivities resource records: "applications:<id>" as <id>, a
 *  jump-list action as its app; an app by the path of its .desktop file as
 *  the favourites spell it, "applications:/…/x.desktop" (AppUrl::stripScheme).
 *  Empty for what is no app. */
[[nodiscard]] QString appIdOf(const QString &resource);

/** The other common spelling of a KDE app's .desktop id: "org.kde.kate.desktop"
 *  for "kate.desktop" and the reverse. Usage is indexed under both, so a lookup
 *  hits whichever AppModel reports. One rule for the frecency scores and the
 *  used-apps set. */
[[nodiscard]] QString otherKdeSpelling(const QString &storageId);

/** The apps of @p resources, in their order (most recent first), each once:
 *  an action launch as its app. Kept in the spelling recorded - the views
 *  look up either. */
[[nodiscard]] QStringList recentFromResources(const QStringList &orderedResources);

/** The apps of @p resources that have been used: each under both its
 *  spellings, an action launch (foo.desktop?action=x) as its app. */
[[nodiscard]] QSet<QString> usedFromResources(const QStringList &resources);
}
