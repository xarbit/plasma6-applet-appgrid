/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "apps/appranking.h"

#include "apps/appmodel.h"
#include "apps/appsearch.h"

#include <limits>

namespace
{
// The run of digits or of other characters starting at @p from.
qsizetype runEnd(const QString &s, qsizetype from)
{
    const bool digits = s.at(from).isDigit();
    qsizetype end = from;
    while (end < s.size() && s.at(end).isDigit() == digits) {
        ++end;
    }
    return end;
}

// Two runs of digits by their value: the shorter number (without leading
// zeros) is the smaller one, equal lengths compare digit by digit.
int compareNumbers(QStringView a, QStringView b)
{
    const auto stripped = [](QStringView n) {
        qsizetype i = 0;
        while (i + 1 < n.size() && n.at(i) == QLatin1Char('0')) {
            ++i;
        }
        return n.mid(i);
    };
    a = stripped(a);
    b = stripped(b);
    if (a.size() != b.size()) {
        return a.size() < b.size() ? -1 : 1;
    }
    return a.compare(b);
}

// Names in the user's order, never by case: localeAwareCompare() compares
// code points under the C/POSIX locale, where "Banana" sorted before
// "apple" (review 2026-12-13, B9-DS - CI's locale showed it). Folded first;
// the plain compare only orders names that differ by case alone. Numbers by
// their value: "App 2" before "App 10" (review 2026-12-14, B5-GLM) - by hand,
// as QCollator's numeric mode is not there under every locale (C, in CI).
}

int AppRanking::compareNames(const QString &l, const QString &r)
{
    const QString a = l.toCaseFolded();
    const QString b = r.toCaseFolded();
    qsizetype i = 0;
    qsizetype j = 0;
    while (i < a.size() && j < b.size()) {
        const qsizetype ie = runEnd(a, i);
        const qsizetype je = runEnd(b, j);
        const bool numbers = a.at(i).isDigit() && b.at(j).isDigit();
        const int order = numbers ? compareNumbers(QStringView(a).mid(i, ie - i), QStringView(b).mid(j, je - j))
                                  : QString::localeAwareCompare(a.mid(i, ie - i), b.mid(j, je - j));
        if (order != 0) {
            return order;
        }
        i = ie;
        j = je;
    }
    if (i < a.size() || j < b.size()) {
        return i < a.size() ? 1 : -1;
    }
    return QString::localeAwareCompare(l, r);
}

bool AppRanking::setFavorites(const QStringList &sids)
{
    if (!m_favorites.set(sids)) {
        return false;
    }
    invalidate();
    return true;
}

bool AppRanking::setDefaultApps(const QStringList &apps)
{
    if (m_defaultApps == apps) {
        return false;
    }
    m_defaultApps = apps;
    m_defaultSet = QSet<QString>(apps.cbegin(), apps.cend());
    invalidate();
    return true;
}

bool AppRanking::setPreferredApps(const QSet<QString> &apps)
{
    if (m_preferred == apps) {
        return false;
    }
    m_preferred = apps;
    invalidate();
    return true;
}

bool AppRanking::setFrecencyScores(const QHash<QString, int> &scores)
{
    if (m_frecency == scores) {
        return false;
    }
    m_frecency = scores;
    return true;
}

bool AppRanking::setUseFrecency(bool use)
{
    if (m_useFrecency == use) {
        return false;
    }
    m_useFrecency = use;
    return true;
}

void AppRanking::invalidate()
{
    m_cache.clear();
}

AppRanking::RowScore AppRanking::rowScore(const QModelIndex &sourceIndex, const AppSearch::Query &query) const
{
    const int sourceRow = sourceIndex.row();
    const auto cached = m_cache.constFind(sourceRow);
    if (cached != m_cache.constEnd()) {
        return *cached;
    }

    RowScore s;
    s.sid = sourceIndex.data(AppModel::StorageIdRole).toString();
    s.name = sourceIndex.data(AppModel::NameRole).toString();
    s.rank.isDefault = m_defaultSet.contains(s.sid);
    s.rank.isPreferred = m_preferred.contains(s.sid);
    s.rank.isFavorite = m_favorites.contains(s.sid);
    // Relevance only matters while searching; skip its role reads + case-folds
    // in the alphabetical / most-used sort modes.
    if (!query.isEmpty()) {
        s.rank.relevance = AppSearch::relevance(sourceIndex, query);
        s.rank.evidence = SearchRanking::evidenceBand(AppSearch::evidence(sourceIndex, query));
        s.rank.native = sourceIndex.data(AppModel::NativeRole).toBool();
        // A synonym of its kind ranks as a keyword of its own, borrowed.
        if (s.rank.relevance == SearchRanking::TierRelated) {
            s.rank.relevance = SearchRanking::TierKeyword;
            s.rank.borrowed = true;
        }
    }
    return *m_cache.insert(sourceRow, s);
}

bool AppRanking::lessThan(const QModelIndex &left, const QModelIndex &right, const Order &order) const
{
    const RowScore l = rowScore(left, order.query);
    const RowScore r = rowScore(right, order.query);

    // The favourites view keeps the favourites' own order, unless the user
    // opted into alphabetical.
    if (order.favoritesOnly) {
        if (order.favoritesAlphabetical) {
            return compareNames(l.name, r.name) < 0;
        }
        // A sid missing from the favourites sorts after every real entry.
        constexpr int kSortToEnd = std::numeric_limits<int>::max();
        return m_favorites.position(l.sid, kSortToEnd) < m_favorites.position(r.sid, kSortToEnd);
    }

    // When searching, rank by match relevance first (SearchRanking::compare);
    // a tie falls through to the name below.
    if (!order.query.isEmpty()) {
        // Use (when opted in) breaks ties between equal matches.
        const auto rank = [&](const RowScore &s) {
            SearchRanking::ResultRank live = s.rank;
            live.usage = m_useFrecency ? m_frecency.value(s.sid, 0) : 0;
            return live;
        };
        if (const int result = SearchRanking::compare(rank(l), rank(r)); result != 0) {
            return result < 0;
        }
    } else if (order.sortMode == MostUsed) {
        const int usedLeft = m_frecency.value(l.sid, 0);
        const int usedRight = m_frecency.value(r.sid, 0);
        if (usedLeft != usedRight) {
            return usedLeft > usedRight;
        }
    }

    return compareNames(l.name, r.name) < 0;
}
