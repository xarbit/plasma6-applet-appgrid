/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "appmodelassembly.h"

#include "nameorder.h"

#include <QCollator>
#include <QHash>
#include <QSet>

#include <algorithm>

AppModelAssembly::Result AppModelAssembly::assemble(const QVector<AppEntry> &occurrences, bool systemMode)
{
    QSet<QString> seen;
    // storageId → index into `apps`, for O(1) "merge category into existing
    // entry" on a repeat occurrence (avoids a linear scan per duplicate on
    // large, heavily-categorised installs).
    QHash<QString, int> seenIndex;
    // Categories in the order first met: the menu order in system mode.
    QStringList categoryOrder;
    QSet<QString> categorySet;
    QVector<AppEntry> apps;
    apps.reserve(occurrences.size());

    for (const auto &occ : occurrences) {
        if (occ.storageId.isEmpty()) {
            continue;
        }
        if (seen.contains(occ.storageId)) {
            if (systemMode) {
                const int existingIdx = seenIndex.value(occ.storageId, -1);
                if (existingIdx >= 0) {
                    auto &existing = apps[existingIdx];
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
    }

    // By name in the one name order (NameOrder::compareNames): "Qt
    // Designer 9" before "... 10" under every locale - QCollator's numeric
    // mode, used here first, is not there under C, as in CI. Stable, so two
    // apps of one name keep the menu's order (the walk's): std::sort could
    // swap them when an unrelated app came (review 2026-12-15, A11-SO).
    std::stable_sort(apps.begin(), apps.end(), [](const AppEntry &a, const AppEntry &b) {
        return NameOrder::compareNames(a.name, b.name) < 0;
    });

    Result result;
    result.apps = std::move(apps);
    result.categories = std::move(categoryOrder);
    // The flat buckets read best alphabetically; system mode keeps the menu's
    // own order (KServiceGroup applies its <Layout>, what kmenuedit writes).
    if (!systemMode) {
        sortForDisplay(result.categories);
    }
    return result;
}

void AppModelAssembly::sortForDisplay(QStringList &categories)
{
    QCollator collator;
    collator.setCaseSensitivity(Qt::CaseInsensitive);
    std::sort(categories.begin(), categories.end(), [&collator](const QString &a, const QString &b) {
        return collator.compare(a, b) < 0;
    });
}

void AppModelAssembly::orderLike(QStringList &categories, const QStringList &order)
{
    QStringList known;
    QStringList rest;
    for (const QString &category : std::as_const(categories)) {
        (order.contains(category) ? known : rest).append(category);
    }
    std::sort(known.begin(), known.end(), [&order](const QString &a, const QString &b) {
        return order.indexOf(a) < order.indexOf(b);
    });
    sortForDisplay(rest);
    categories = known + rest;
}
