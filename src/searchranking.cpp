/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "searchranking.h"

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
// Not Hangul: Korean spaces its words (port of main bde7a3a).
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
    // Chinese, Japanese, Thai ... put no space between words, so a boundary is
    // anywhere (port of main 8067e60).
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
              const QString &query)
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
    // matching freedesktop category siblings (Game, ArcadeGame, OfficeApp …).
    // Plural queries also test the singularized form so "games" matches
    // "Game" / "ArcadeGame" — see singularize().
    const QString singularQuery = singularize(query);
    for (const auto &cat : categories) {
        if (cat.contains(query, Qt::CaseInsensitive)) {
            return TierKeyword;
        }
        if (!singularQuery.isEmpty() && cat.contains(singularQuery, Qt::CaseInsensitive)) {
            return TierKeyword;
        }
    }

    if (name.contains(query, Qt::CaseInsensitive)) {
        return TierNameMidword;
    }
    // Every other field the filter matches on: a Comment hit beside a
    // GenericName (#210 keeps those below the generic name), a mid-word one
    // in either. The filter accepted these rows, and they ranked as no match
    // (port of main ab9d58e).
    if (genericName.contains(query, Qt::CaseInsensitive) || comment.contains(query, Qt::CaseInsensitive)) {
        return TierNameMidword;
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
}
