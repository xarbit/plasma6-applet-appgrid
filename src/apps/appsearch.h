/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include <QModelIndex>
#include <QString>

class QAbstractItemModel;

/**
 * Searching apps by the AppModel roles of their rows: which rows a query
 * matches, how well, and what word completes it. SearchRanking scores plain
 * strings; this reads them off a model row.
 */
namespace AppSearch
{
/** A query, folded once for the per-row matching. */
struct Query {
    // As typed (what searchText() reports back).
    QString text;
    // Trimmed: what ranks the rows ("kate " ranks like "kate").
    QString trimmed;
    // Case-folded (simple folding, as the CaseInsensitive compares).
    QString folded;
    // The folded words, and each one's naive singular ("games" → "game"), or
    // empty: a row matches when every word is found, in any field, in any
    // order, and a plural still reaches the singular category.
    QStringList words;
    QStringList wordsSingular;
    // Each word without its hyphens ("e-mail" → "email"), or empty when it
    // has none: found in a row that writes it without.
    QStringList wordsUnhyphenated;
    // The whole folded query's singular, or empty.
    QString foldedSingular;
    // Typed on past its last word ("file "): that word is whole - a hit that
    // is only the start of a longer word ("Filelight") ranks mid-word.
    bool lastWordEnded = false;

    [[nodiscard]] static Query of(const QString &text);
    // Blank counts as empty: a lone space is no search - it switched views
    // but neither filtered nor ranked.
    [[nodiscard]] bool isEmpty() const
    {
        return trimmed.isEmpty();
    }
    /** Whether a row with @p rowText (see haystack()) matches. An empty
     *  query matches every row. */
    [[nodiscard]] bool matches(const QString &rowText) const;
};

/** The folded text a query is matched against: the name, generic name,
 *  keywords, categories and comment of @p index (not the install source:
 *  "sys" matched every app by "System"). */
[[nodiscard]] QString haystack(const QModelIndex &index);

/** How many of the row's texts say every word of @p query, each at a word's
 *  start (hyphens aside): name, generic name, kinds, keywords, description,
 *  menu categories, borrowed words - each counted once. */
[[nodiscard]] int evidence(const QModelIndex &index, const Query &query);

/** SearchRanking::relevance() of the row @p index for @p query. The query
 *  is split and singularised once, in Query::of(), not per row. */
[[nodiscard]] int relevance(const QModelIndex &index, const Query &query);

/** The inline completion for @p query from the first @p scanLimit rows of
 *  @p ranked (best first): the first name that starts with it, else the
 *  first generic name with it as its first word, else the word the rows
 *  share most in any text that is searched. Empty if none. */
[[nodiscard]] QString completion(const QAbstractItemModel &ranked, const QString &query, int scanLimit);
}
