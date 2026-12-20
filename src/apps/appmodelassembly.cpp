/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "apps/appmodelassembly.h"

#include "apps/appranking.h"

#include <QHash>
#include <QSet>

#include <algorithm>

AppModelAssembly::Result AppModelAssembly::assemble(const QVector<AppEntry> &occurrences)
{
    QSet<QString> seen;
    // storageId → index into `apps`, for O(1) "merge category into existing
    // entry" on a repeat occurrence (avoids a linear scan per duplicate on
    // large, heavily-categorised installs).
    QHash<QString, int> seenIndex;
    // Categories in the order first met: the menu's.
    QStringList categoryOrder;
    QSet<QString> categorySet;
    QVector<AppEntry> apps;
    apps.reserve(occurrences.size());

    // The occurrence's place in the walk: in each folder, the menu's order.
    int walk = -1;
    for (const auto &occ : occurrences) {
        ++walk;
        if (occ.storageId.isEmpty()) {
            continue;
        }
        if (seen.contains(occ.storageId)) {
            const int existingIdx = seenIndex.value(occ.storageId, -1);
            if (existingIdx >= 0) {
                auto &existing = apps[existingIdx];
                for (const QString &folder : occ.folders) {
                    if (!existing.folders.contains(folder)) {
                        existing.folders.append(folder);
                        existing.menuPositions.append(walk);
                    }
                }
                for (const auto &cat : occ.categories) {
                    if (!existing.categories.contains(cat)) {
                        existing.categories.append(cat);
                        if (!categorySet.contains(cat)) {
                            categorySet.insert(cat);
                            categoryOrder.append(cat);
                        }
                    }
                }
            }
            continue;
        }
        seen.insert(occ.storageId);
        // An empty-name occurrence still claims the id (it was marked seen) so a
        // later named duplicate is suppressed, matching the original walk.
        if (occ.name.isEmpty()) {
            continue;
        }

        seenIndex.insert(occ.storageId, apps.size());
        for (const auto &cat : occ.categories) {
            if (!categorySet.contains(cat)) {
                categorySet.insert(cat);
                categoryOrder.append(cat);
            }
        }
        apps.append(occ);
        apps.last().menuPositions = QList<int>(occ.folders.size(), walk);
    }

    // By name in the one name order (AppRanking::compareNames): "Qt
    // Designer 9" before "... 10" under every locale - QCollator's numeric
    // mode, used here first, is not there under C, as in CI. Stable, so two
    // apps of one name keep the menu's order (the walk's): std::sort could
    // swap them when an unrelated app came (review 2026-12-15, A11-SO).
    std::stable_sort(apps.begin(), apps.end(), [](const AppEntry &a, const AppEntry &b) {
        return AppRanking::compareNames(a.name, b.name) < 0;
    });

    Result result;
    result.apps = std::move(apps);
    result.categories = std::move(categoryOrder);
    return result;
}
