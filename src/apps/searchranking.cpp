/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "apps/searchranking.h"

#include <cstdlib>

namespace SearchRanking
{
QString singularize(const QString &query)
{
    // "-ss" is no plural ("press", "class", "access"): its "singular" was an
    // artefact that ranked "Presage" above "Impress" (review 2026-12-15,
    // B2-SO).
    if (query.size() < 4 || !query.endsWith(QLatin1Char('s'), Qt::CaseInsensitive) || query.endsWith(QLatin1String("ss"), Qt::CaseInsensitive)) {
        return {};
    }
    return query.chopped(1);
}

namespace
{
// Scripts written without spaces between words: every character can start one.
// Not Hangul: Korean spaces its words (review 2026-12-14 second round, B5-DS).
bool unspacedScript(QChar c)
{
    switch (c.script()) {
    case QChar::Script_Han:
    case QChar::Script_Hiragana:
    case QChar::Script_Katakana:
    case QChar::Script_Thai:
    case QChar::Script_Lao:
    case QChar::Script_Khmer:
    case QChar::Script_Myanmar:
        return true;
    default:
        return false;
    }
}
}

bool containsAtWordBoundary(const QString &haystack, const QString &needle)
{
    if (needle.isEmpty()) {
        return false;
    }
    // Chinese, Japanese, Thai … put no space between words, so a boundary is
    // anywhere: "音乐" in "网易云音乐" is a word, not a mid-word hit at the
    // bottom tier (review 2026-12-14, B5-DS).
    if (unspacedScript(needle.at(0)) && haystack.contains(needle, Qt::CaseInsensitive)) {
        return true;
    }
    int from = 0;
    while (true) {
        const int idx = haystack.indexOf(needle, from, Qt::CaseInsensitive);
        if (idx < 0) {
            return false;
        }
        if (idx == 0 || !haystack.at(idx - 1).isLetterOrNumber()) {
            return true;
        }
        from = idx + 1;
    }
}

int relevance(const QString &name,
              const QString &genericName,
              const QString &comment,
              const QStringList &keywords,
              const QStringList &categories,
              const QString &query,
              const QStringList &related)
{
    if (query.isEmpty()) {
        return TierNoMatch;
    }

    if (name.startsWith(query, Qt::CaseInsensitive)) {
        return TierNamePrefix;
    }
    if (containsAtWordBoundary(name, query)) {
        return TierNameWordBoundary;
    }

    if (containsAtWordBoundary(genericName, query)) {
        return TierGeneric;
    }
    // Fallback: many .desktop files omit GenericName entirely (third-party
    // apps especially), leaving Comment as the only descriptive field. Treat
    // it as tier 2 only when GenericName is missing so apps that properly fill
    // both don't get double-counted.
    if (genericName.isEmpty() && containsAtWordBoundary(comment, query)) {
        return TierGeneric;
    }

    for (const auto &kw : keywords) {
        if (kw.contains(query, Qt::CaseInsensitive)) {
            return TierKeyword;
        }
    }

    // Categories share tier 3: typing "game" or "office" should pull in the
    // apps of the category of that name, as the menu shows it (Games, Office).
    // A plural ("games") is AppSearch::relevance()'s: it asks for the singular
    // too, made once per query and not here for every row.
    for (const auto &cat : categories) {
        if (cat.contains(query, Qt::CaseInsensitive)) {
            return TierKeyword;
        }
    }
    // A word the app's own description says, beside a GenericName: below
    // the generic name (#210), as good as a keyword of its own - not below
    // a word another app of its kind lends ("code" on Zed's "code editor"
    // ranked under the editors that only borrow it).
    if (containsAtWordBoundary(comment, query)) {
        return TierKeyword;
    }

    if (name.contains(query, Qt::CaseInsensitive)) {
        return TierNameMidword;
    }
    // Every other field the filter matches on (AppSearch's haystack): a
    // Comment hit beside a GenericName (#210 keeps those below the generic
    // name), a mid-word one in either. The filter accepted these rows, and
    // they ranked as no match (review 2026-12-14, B1-DS).
    if (genericName.contains(query, Qt::CaseInsensitive) || comment.contains(query, Qt::CaseInsensitive)) {
        return TierNameMidword;
    }

    // A word of another app of the same kind ("console" on a terminal
    // whose own .desktop file does not say it): found, after every app
    // that says it of itself.
    for (const auto &word : related) {
        if (word.contains(query, Qt::CaseInsensitive)) {
            return TierRelated;
        }
    }

    return TierNoMatch;
}

QString completionWord(const QString &text, const QString &query)
{
    if (query.isEmpty() || text.isEmpty()) {
        return {};
    }
    const QString folded = query.toCaseFolded();
    const int n = text.size();
    int i = 0;
    while (i < n) {
        while (i < n && !text.at(i).isLetterOrNumber()) {
            ++i;
        }
        const int start = i;
        while (i < n && text.at(i).isLetterOrNumber()) {
            ++i;
        }
        if (i - start > query.size()) {
            const QString word = text.mid(start, i - start);
            if (word.toCaseFolded().startsWith(folded)) {
                return word;
            }
        }
    }
    return {};
}

QString completionPhrase(const QString &text, const QString &query)
{
    if (query.isEmpty() || text.isEmpty()) {
        return {};
    }
    const QString foldedText = text.toCaseFolded();
    const QString foldedQuery = query.toCaseFolded();
    qsizetype from = 0;
    while ((from = foldedText.indexOf(foldedQuery, from)) >= 0) {
        if (from == 0 || !text.at(from - 1).isLetterOrNumber()) {
            qsizetype end = from + query.size();
            // After a trailing space: through the next word.
            if (query.back().isSpace()) {
                while (end < text.size() && !text.at(end).isLetterOrNumber()) {
                    ++end;
                }
            }
            while (end < text.size() && text.at(end).isLetterOrNumber()) {
                ++end;
            }
            if (end > from + query.size()) {
                return text.mid(from, end - from);
            }
        }
        ++from;
    }
    return {};
}

QString completionJoined(const QString &text, const QString &query)
{
    if (query.isEmpty() || text.isEmpty() || query.contains(QLatin1Char(' '))) {
        return {};
    }
    const QString folded = query.toCaseFolded();
    const qsizetype n = text.size();
    for (qsizetype start = 0; start < n; ++start) {
        if (!text.at(start).isLetterOrNumber() || (start > 0 && text.at(start - 1).isLetterOrNumber())) {
            continue;
        }
        // The letters from this word's start on, spaces and hyphens left out,
        // as far as the query reaches - then to the end of that word.
        QString run;
        qsizetype i = start;
        qsizetype firstWordEnd = -1;
        while (i < n && run.size() < query.size()) {
            const QChar c = text.at(i);
            if (c.isLetterOrNumber()) {
                run += c;
            } else if (c == QLatin1Char(' ') || c == QLatin1Char('-')) {
                if (firstWordEnd < 0) {
                    firstWordEnd = run.size();
                }
            } else {
                break;
            }
            ++i;
        }
        // Inside its first word still: completionWord() completes that.
        if (run.toCaseFolded() != folded || firstWordEnd < 0 || firstWordEnd >= query.size()) {
            continue;
        }
        while (i < n && text.at(i).isLetterOrNumber()) {
            run += text.at(i++);
        }
        if (run.size() > query.size()) {
            return run;
        }
    }
    return {};
}

QString withoutHyphens(const QString &text)
{
    QString out = text;
    out.remove(QLatin1Char('-'));
    out.remove(QChar(0x2010)); // hyphen
    out.remove(QChar(0x2011)); // non-breaking hyphen
    return out;
}

QString withoutSpaces(const QString &text)
{
    QString out = text;
    out.remove(QLatin1Char(' '));
    return out;
}

QStringList trimmedForms(const QString &word)
{
    constexpr qsizetype kMinWord = 5;
    constexpr qsizetype kMinForm = 4;
    constexpr qsizetype kMaxTrim = 2;
    QStringList forms;
    if (word.size() < kMinWord || word.contains(QLatin1Char(' '))) {
        return forms;
    }
    for (qsizetype trim = 1; trim <= kMaxTrim && word.size() - trim >= kMinForm; ++trim) {
        // Only in front: "e", "k", "x" before a word ("email", "kmail",
        // "xterm"). Not at its end: typing on narrows the search, so
        // "firefoxz" must not still find Firefox, nor "kater" Kate.
        forms.append(word.mid(trim));
    }
    return forms;
}

namespace
{
// The in-tier order: starred favourite, role default, usage, mime default.
int compareInTier(const ResultRank &a, const ResultRank &b)
{
    if (a.isFavorite != b.isFavorite) {
        return a.isFavorite ? -1 : 1;
    }
    if (a.isPreferred != b.isPreferred) {
        return a.isPreferred ? -1 : 1;
    }
    if (a.usage != b.usage) {
        return a.usage > b.usage ? -1 : 1;
    }
    if (a.isDefault != b.isDefault) {
        return a.isDefault ? -1 : 1;
    }
    return 0;
}
}

int compare(const ResultRank &a, const ResultRank &b)
{
    if (a.relevance == b.relevance) {
        if (const int inTier = compareInTier(a, b); inTier != 0) {
            return inTier;
        }
        // A synonym is as good a match: who uses which app decides. Only
        // where nothing does, the app that says the word of itself goes
        // first - not the alphabet.
        if (a.borrowed != b.borrowed) {
            return a.borrowed ? 1 : -1;
        }
        return 0;
    }
    // Promotion: a result may climb exactly one tier when it beats the other
    // on the in-tier key (so a frequently used generic-name match outranks a
    // never-launched name match). Endpoint tiers are inviolate:
    //   TierNamePrefix — must always win
    //   TierNameMidword — must always lose
    // and the generic<->keyword boundary is never crossed: keywords are a
    // marketing tag bag, generic/Comment text is a semantic signal. That
    // leaves only the name word-boundary <-> generic-name pair.
    const bool endpointInvolved =
        a.relevance == TierNamePrefix || b.relevance == TierNamePrefix || a.relevance == TierNameMidword || b.relevance == TierNameMidword;
    const bool keywordVsGenericBoundary =
        (a.relevance == TierGeneric && b.relevance == TierKeyword) || (a.relevance == TierKeyword && b.relevance == TierGeneric);
    if (!endpointInvolved && !keywordVsGenericBoundary && std::abs(a.relevance - b.relevance) <= 1) {
        if (const int inTier = compareInTier(a, b); inTier != 0) {
            return inTier;
        }
    }
    return a.relevance < b.relevance ? -1 : 1;
}
}
