/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include <QString>
#include <QStringList>

/**
 * Pure search-relevance scoring extracted from AppFilterModel so the tier
 * logic can be unit-tested with plain strings, independent of the proxy
 * model and its role data.
 */
namespace SearchRanking
{
// Relevance tiers (lower = better match). Shared by relevance() and the
// promotion guard in AppFilterModel::lessThan().
inline constexpr int TierNamePrefix = 0; // name starts with query
inline constexpr int TierNameWordBoundary = 1; // word-boundary substring in name
inline constexpr int TierGeneric = 2; // word-boundary in generic name / Comment fallback
inline constexpr int TierKeyword = 3; // keyword or category contains query; word-boundary in Comment beside a GenericName
inline constexpr int TierNameMidword = 4; // mid-word in name; any other generic name / Comment hit
inline constexpr int TierRelated = 5; // only a word of another app of the same kind (SearchTerms); ranks as TierKeyword, borrowed
inline constexpr int TierNoMatch = 6; // matches no field (the filter drops it)

/** Naive plural strip: "games" → "game", or empty when not applicable.
 *  Capped at queries of 4+ chars so short tokens like "es"/"is"/"os" don't
 *  lose their final letter. No real stemmer — covers the common English case. */
[[nodiscard]] QString singularize(const QString &query);

/** True when @p needle appears at a word boundary in @p haystack — at
 *  position 0 or just after a non-alphanumeric character. */
[[nodiscard]] bool containsAtWordBoundary(const QString &haystack, const QString &needle);

/** Relevance tier for an app's text fields against @p query. Lower is a
 *  better match; TierNoMatch means it should be filtered out. @p related
 *  are the words of other apps of its kind: found by, below everything
 *  the app says of itself. */
[[nodiscard]] int relevance(const QString &name,
                            const QString &genericName,
                            const QString &comment,
                            const QStringList &keywords,
                            const QStringList &categories,
                            const QString &query,
                            const QStringList &related = {});

/** First whitespace/punctuation-delimited word in @p text whose case-folded
 *  form starts with (case-folded) @p query and is strictly longer than it, in
 *  its original casing; empty if none. Drives the search field's inline
 *  completion ("te" against "Terminal emulator" → "Terminal"). */
[[nodiscard]] QString completionWord(const QString &text, const QString &query);

/** For a query of more words ("code e", "code "): the words of @p text from
 *  where @p query starts at a word boundary to the end of the word the query
 *  ends in - or of the next word, after a trailing space - in the text's
 *  casing; empty if the text holds no such run. "code e" against "A code
 *  editor." → "code editor". */
[[nodiscard]] QString completionPhrase(const QString &text, const QString &query);

/** For a query typed on past a word's end without a space ("webbro",
 *  "terminale"): the words of @p text from a word's start run together, to
 *  the end of the word the query ends in, in the text's casing - "Web
 *  Browser" → "WebBrowser". Empty when the query stays inside one word
 *  (completionWord's) or the text holds no such run. */
[[nodiscard]] QString completionJoined(const QString &text, const QString &query);

/** @p text without its hyphens: "E-Mail" is found by "email". */
[[nodiscard]] QString withoutHyphens(const QString &text);

/** True when @p word appears in @p text as a whole word: at a word boundary
 *  and followed by no letter or digit ("file" in "File Manager", in "Find
 *  Files/Folders" not "files"; not in "Filelight"). */
[[nodiscard]] bool containsWholeWord(const QString &text, const QString &word);

/** @p text without its spaces: "Web Browser" is found by "webbrowser". */
[[nodiscard]] QString withoutSpaces(const QString &text);

/** What orders two results of the same search, apart from their names. */
struct ResultRank {
    int relevance = TierNoMatch;
    // How much it was used lately (KActivities), when that ranking is on.
    int usage = 0;
    // Starred in AppGrid's favourites.
    bool isFavorite = false;
    // A role default (browser / mail / file manager / terminal).
    bool isPreferred = false;
    // A mimeapps.list default for some type.
    bool isDefault = false;
    // Matched only by a word of another app of its kind (TierRelated, ranked
    // as TierKeyword): as good a match as the word's own app, which goes
    // first only when nothing else tells them apart.
    bool borrowed = false;
    // How many of the app's texts say the query (evidenceBand()): what
    // decides within a tier when nothing of the user's does, and across the
    // name and generic-name tiers.
    int evidence = 0;
    // Made for the running desktop (a KDE app under Plasma).
    bool native = false;
};

/** The band of @p fields - how many of an app's texts say the query, each
 *  at a word's start: 0 for one or none, 1 for two or three, 2 for four or
 *  more. */
[[nodiscard]] int evidenceBand(int fields);

/** Order two results of the same search: <0 when @p a ranks first, >0 when
 *  @p b does, 0 when they tie (the caller then orders them by name).
 *
 *  Within a tier, a role default (the default terminal, browser, ...) wins,
 *  then a starred favourite, then usage, then the app more of whose texts
 *  say the query (in bands), then a mime default, then one made for the
 *  running desktop, then the app that says
 *  the matched word of itself over one that only borrows it. Across tiers the
 *  better tier wins, except that between the name word-boundary and
 *  generic-name tiers the same comparison may lift a result exactly one tier
 *  — so typing "terminal" puts your favourite, else default, else most used
 *  terminal first. Promotion and the in-tier order use one key, which keeps this a
 *  strict weak ordering (a sort over it is well defined). */
[[nodiscard]] int compare(const ResultRank &a, const ResultRank &b);
}
