/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "apps/appsearch.h"

#include <QRegularExpression>

#include <algorithm>

#include "apps/appmodel.h"
#include "search/searchranking.h"

#include <QAbstractItemModel>

namespace AppSearch
{
namespace
{
// Compiled once, not per row on every keystroke (review 2026-12-13, B3-MI).
const QRegularExpression &whitespace()
{
    static const QRegularExpression re(QStringLiteral("\\s+"));
    return re;
}
}

Query Query::of(const QString &text)
{
    Query query;
    query.text = text;
    query.trimmed = text.trimmed();
    query.folded = query.trimmed.toCaseFolded();
    query.words = query.folded.split(whitespace(), Qt::SkipEmptyParts);
    for (const QString &word : std::as_const(query.words)) {
        query.wordsSingular.append(SearchRanking::singularize(word));
    }
    query.foldedSingular = SearchRanking::singularize(query.folded);
    return query;
}

bool Query::matches(const QString &rowText) const
{
    // The row text is folded already, so a case-sensitive contains() does.
    // Every word, anywhere: a trailing space or "kate editor" (name and
    // generic name) must not empty the list.
    for (qsizetype i = 0; i < words.size(); ++i) {
        const QString &singular = wordsSingular.at(i);
        if (!rowText.contains(words.at(i)) && (singular.isEmpty() || !rowText.contains(singular))) {
            return false;
        }
    }
    return true;
}

QString haystack(const QModelIndex &index)
{
    const QStringList parts{
        index.data(AppModel::NameRole).toString(),
        index.data(AppModel::GenericNameRole).toString(),
        index.data(AppModel::KeywordsRole).toStringList().join(QLatin1Char('\n')),
        index.data(AppModel::CategoryNamesRole).toStringList().join(QLatin1Char('\n')),
        index.data(AppModel::CommentRole).toString(),
        // Not the install source: "System" is on nearly every app, so "sys"
        // matched all of them, and relevance() - which reads exactly these
        // fields - left the rest at the bottom as no match (review
        // 2026-12-13, A3-DS).
    };
    return parts.join(QLatin1Char('\n')).toCaseFolded();
}

int relevance(const QModelIndex &index, const Query &query)
{
    const QString name = index.data(AppModel::NameRole).toString();
    const QString genericName = index.data(AppModel::GenericNameRole).toString();
    const QString comment = index.data(AppModel::CommentRole).toString();
    const QStringList keywords = index.data(AppModel::KeywordsRole).toStringList();
    const QStringList categories = index.data(AppModel::CategoryNamesRole).toStringList();
    // The tier of @p q, or of its singular when that ranks better: the filter
    // accepts a plural query by its singular ("games" for "Game Center"). The
    // singular is a guess at a category's word, so it ranks no higher than a
    // keyword or category hit: "press" lost its last "s" and put "Presage" at
    // the top as a name prefix (review 2026-12-14, B4-DS).
    const auto rank = [&](const QString &q, const QString &singular) {
        const int tier = SearchRanking::relevance(name, genericName, comment, keywords, categories, q);
        if (singular.isEmpty()) {
            return tier;
        }
        const int bySingular = SearchRanking::relevance(name, genericName, comment, keywords, categories, singular);
        return std::min(tier, std::max(bySingular, int(SearchRanking::TierKeyword)));
    };
    const int whole = rank(query.folded, query.foldedSingular);
    if (whole != SearchRanking::TierNoMatch) {
        return whole;
    }
    // Several words the filter found apart ("kate editor"): every word must
    // match, so the row ranks by its weakest word.
    if (query.words.size() < 2) {
        return whole;
    }
    int weakest = SearchRanking::TierNamePrefix;
    for (qsizetype i = 0; i < query.words.size(); ++i) {
        weakest = std::max(weakest, rank(query.words.at(i), query.wordsSingular.at(i)));
    }
    return weakest;
}

QString completion(const QAbstractItemModel &ranked, const QString &query, int scanLimit)
{
    if (query.isEmpty()) {
        return {};
    }
    const QString folded = query.toCaseFolded();
    const int limit = qMin(ranked.rowCount(), scanLimit);

    // Pass 1: an app whose *name* starts with the query — complete the whole
    // name (e.g. "vi" → "Visual Studio Code"), highest-ranked first.
    for (int i = 0; i < limit; ++i) {
        const QString name = ranked.index(i, 0).data(AppModel::NameRole).toString();
        if (name.size() > query.size() && name.toCaseFolded().startsWith(folded)) {
            return name;
        }
    }

    // Pass 2: no name prefix-matched — complete to the best matching *word*
    // across name / generic name / keywords, so a fuzzy top hit (a terminal
    // named "Ghostty") still completes "te" → "terminal" from its term.
    for (int i = 0; i < limit; ++i) {
        const auto index = ranked.index(i, 0);
        QStringList fields{
            index.data(AppModel::NameRole).toString(),
            index.data(AppModel::GenericNameRole).toString(),
        };
        fields += index.data(AppModel::KeywordsRole).toStringList();
        for (const auto &field : std::as_const(fields)) {
            const QString word = SearchRanking::completionWord(field, query);
            if (!word.isEmpty()) {
                return word;
            }
        }
    }
    return {};
}
}
