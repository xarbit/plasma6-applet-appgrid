/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "apps/appsearch.h"

#include <QHash>
#include <QRegularExpression>
#include <QSet>

#include <algorithm>

#include "apps/appmodel.h"
#include "apps/searchranking.h"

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

// What a row says of itself: the texts the completion offers words from.
// The search matches these and the words its kind lends (haystack()), so
// what the completion offers is always found - but a borrowed word never
// becomes the word offered: the row's own words are.
// The words that name the app - all of its own texts but the description:
// the ones also searched run together ("webbrowser").
QStringList namingFields(const QModelIndex &index)
{
    QStringList fields{index.data(AppModel::NameRole).toString(), index.data(AppModel::GenericNameRole).toString()};
    fields += index.data(AppModel::KeywordsRole).toStringList();
    fields += index.data(AppModel::SearchTermsRole).toStringList();
    fields += index.data(AppModel::KindTermsRole).toStringList();
    fields += index.data(AppModel::CategoryNamesRole).toStringList();
    return fields;
}

QStringList ownFields(const QModelIndex &index)
{
    QStringList fields = namingFields(index);
    fields += index.data(AppModel::CommentRole).toString();
    // Not the install source: "System" is on nearly every app, so "sys"
    // matched all of them, and relevance() - which reads exactly these
    // fields - left the rest at the bottom as no match (review
    // 2026-12-13, A3-DS).
    return fields;
}

// A generic name of more words is a sentence, not a term to complete to.
constexpr int kMaxTermWords = 3;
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
        const QString plain = SearchRanking::withoutHyphens(word);
        query.wordsUnhyphenated.append(plain == word ? QString() : plain);
        query.wordsTrimmed.append(SearchRanking::trimmedForms(plain));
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
        const QString &plain = wordsUnhyphenated.at(i);
        if (rowText.contains(words.at(i)) || (!singular.isEmpty() && rowText.contains(singular)) || (!plain.isEmpty() && rowText.contains(plain))) {
            continue;
        }
        // A form a letter or two shorter, at a word's start: "email" in
        // "mail client" - as relevance() ranks it, so no row passes here
        // that ranks as no match.
        const QStringList &forms = wordsTrimmed.at(i);
        if (std::none_of(forms.cbegin(), forms.cend(), [&rowText](const QString &form) {
                return SearchRanking::containsAtWordBoundary(rowText, form);
            })) {
            return false;
        }
    }
    return true;
}

QString haystack(const QModelIndex &index)
{
    const QString text = (ownFields(index) + index.data(AppModel::RelatedTermsRole).toStringList()).join(QLatin1Char('\n')).toCaseFolded();
    // And without its hyphens: "email" finds "E-Mail-Client".
    const QString unhyphenated = SearchRanking::withoutHyphens(text);
    QString out = unhyphenated == text ? text : text + QLatin1Char('\n') + unhyphenated;
    // And the words that name the app without their spaces - not its
    // description, whose words run on into nonsense: "webbrowser" finds
    // "Web Browser".
    QStringList named = namingFields(index);
    for (QString &word : named) {
        word = SearchRanking::withoutSpaces(SearchRanking::withoutHyphens(word));
    }
    return out + QLatin1Char('\n') + named.join(QLatin1Char('\n')).toCaseFolded();
}

int relevance(const QModelIndex &index, const Query &query)
{
    const QString name = index.data(AppModel::NameRole).toString();
    const QString genericName = index.data(AppModel::GenericNameRole).toString();
    const QString comment = index.data(AppModel::CommentRole).toString();
    // The untranslated words count as keywords: an English word finds the
    // app in every language.
    const QStringList keywords = index.data(AppModel::KeywordsRole).toStringList() + index.data(AppModel::SearchTermsRole).toStringList();
    const QStringList categories = index.data(AppModel::CategoryNamesRole).toStringList();
    const QStringList related = index.data(AppModel::RelatedTermsRole).toStringList();
    // What kind of app it is, by its own categories ("Email"): as telling as
    // its generic name, so ranked with it - "email" puts the mail clients
    // beside an app whose generic name says "email".
    const QString kinds = index.data(AppModel::KindTermsRole).toStringList().join(QLatin1Char('\n'));
    // The tier of @p q, or of its singular when that ranks better: the filter
    // accepts a plural query by its singular ("games" for "Game Center"). The
    // singular is a guess at a category's word, so it ranks no higher than a
    // keyword or category hit: "press" lost its last "s" and put "Presage" at
    // the top as a name prefix (review 2026-12-14, B4-DS).
    // The same fields without their hyphens, for "email" against "E-Mail":
    // matched as well, the better tier counts - the fields as they are keep
    // their word boundaries ("client" in "E-Mail-Client").
    const auto unhyphenated = [](QStringList words) {
        for (QString &word : words) {
            word = SearchRanking::withoutHyphens(word);
        }
        return words;
    };
    const QString plainName = SearchRanking::withoutHyphens(name);
    const QString plainGeneric = SearchRanking::withoutHyphens(genericName);
    const QString plainComment = SearchRanking::withoutHyphens(comment);
    const QStringList plainKeywords = unhyphenated(keywords);
    const QStringList plainCategories = unhyphenated(categories);
    const QStringList plainRelated = unhyphenated(related);
    const bool fieldsHyphenated = plainName != name || plainGeneric != genericName || plainComment != comment || plainKeywords != keywords
        || plainCategories != categories || plainRelated != related;
    // The words that name the app run together, as haystack() has them:
    // "webbrowser" is "Web Browser". Not the description: its words run on
    // into nonsense.
    const auto joined = [](QStringList words) {
        for (QString &word : words) {
            word = SearchRanking::withoutSpaces(word);
        }
        return words;
    };
    const QString joinedName = SearchRanking::withoutSpaces(plainName);
    const QString joinedGeneric = SearchRanking::withoutSpaces(plainGeneric);
    const QStringList joinedKeywords = joined(plainKeywords);
    const QStringList joinedCategories = joined(plainCategories);
    const QString joinedKinds = SearchRanking::withoutSpaces(kinds);
    const auto tierOf = [&](const QString &q) {
        int tier = SearchRanking::relevance(name, genericName, comment, keywords, categories, q, related);
        if (tier > SearchRanking::TierGeneric && SearchRanking::containsAtWordBoundary(kinds, q)) {
            tier = SearchRanking::TierGeneric;
        }
        const QString plainQuery = SearchRanking::withoutHyphens(q);
        if (fieldsHyphenated || plainQuery != q) {
            tier = std::min(tier, SearchRanking::relevance(plainName, plainGeneric, plainComment, plainKeywords, plainCategories, plainQuery, plainRelated));
        }
        if (plainQuery.contains(QLatin1Char(' '))) {
            return tier;
        }
        tier = std::min(tier, SearchRanking::relevance(joinedName, joinedGeneric, QString(), joinedKeywords, joinedCategories, plainQuery));
        if (tier > SearchRanking::TierGeneric && SearchRanking::containsAtWordBoundary(joinedKinds, plainQuery)) {
            tier = SearchRanking::TierGeneric;
        }
        if (tier != SearchRanking::TierNoMatch) {
            return tier;
        }
        // A letter or two more than a word of the app's, at that word's
        // start ("email" for "Mail Client"): a close match, ranked as a
        // borrowed one.
        const QStringList fields = QStringList{plainName, plainGeneric, plainComment, kinds} + plainKeywords + plainCategories + plainRelated;
        for (const QString &form : SearchRanking::trimmedForms(plainQuery)) {
            for (const QString &field : fields) {
                if (SearchRanking::containsAtWordBoundary(field, form)) {
                    return int(SearchRanking::TierRelated);
                }
            }
        }
        return tier;
    };
    const auto rank = [&](const QString &q, const QString &singular) {
        const int tier = tierOf(q);
        if (singular.isEmpty()) {
            return tier;
        }
        const int bySingular = tierOf(singular);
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

    // Pass 2: a kind of app whose first word is typed — the whole term
    // ("web" → "Web Browser"), also further into it ("web ", "web br").
    for (int i = 0; i < limit; ++i) {
        const QString term = ranked.index(i, 0).data(AppModel::GenericNameRole).toString();
        const qsizetype firstWord = term.indexOf(QLatin1Char(' '));
        if (firstWord > 0 && query.size() >= firstWord && term.size() > query.size() && term.toCaseFolded().startsWith(folded)
            && term.split(whitespace(), Qt::SkipEmptyParts).size() <= kMaxTermWords) {
            return term;
        }
    }

    // Pass 3: the word most of the rows share, a better row counting more.
    // The first one found was the word of whatever app came first: "inter"
    // gave a GUI designer's "Interface" above fourteen apps for the Internet.
    struct Candidate {
        QString word;
        double weight = 0;
    };
    QHash<QString, Candidate> candidates;
    Candidate best;
    for (int i = 0; i < limit; ++i) {
        QSet<QString> inThisRow;
        const QModelIndex row = ranked.index(i, 0);
        const QStringList naming = namingFields(row);
        const QStringList fields = ownFields(row);
        for (qsizetype f = 0; f < fields.size(); ++f) {
            const QString &field = fields.at(f);
            // A query of more words completes the run of words it starts
            // ("code e" → "code editor"); one word, a word - or, typed on
            // past a word's end, the words that name the app run together
            // ("webbro" → "webbrowser"), as the search finds them.
            QString word;
            if (query.contains(QLatin1Char(' '))) {
                word = SearchRanking::completionPhrase(field, query);
            } else {
                word = SearchRanking::completionWord(field, query);
                if (word.isEmpty() && f < naming.size()) {
                    word = SearchRanking::completionJoined(field, query);
                }
            }
            const QString key = word.toCaseFolded();
            if (word.isEmpty() || inThisRow.contains(key)) {
                continue;
            }
            inThisRow.insert(key);
            Candidate &candidate = candidates[key];
            if (candidate.word.isEmpty()) {
                candidate.word = word;
            }
            candidate.weight += 1.0 / (i + 1);
            // Of equals the one found first stays.
            if (candidate.weight > best.weight) {
                best = candidate;
            }
        }
    }
    return best.word;
}
}
