# Search pipeline

How AppGrid turns a string in the search bar into the ranked list the user
sees. Reflects the code in `src/appfiltermodel.cpp`, `src/appsearch.cpp`,
`src/appranking.cpp`, `src/searchranking.cpp`, `src/launchbookkeeping.cpp`,
`src/runnerfiltermodel.cpp`, `src/unifiedsearchmodel.cpp`,
`src/frecencyprovider.cpp`, `src/runnerservice.cpp` (the debounce and its
leading edge) and `src/searchselection.cpp` (which row is selected).

## Layers at a glance

```
       search bar text
              │
              ▼
   ┌──────────────────────┐         ┌──────────────────────┐
   │   AppFilterModel     │         │  RunnerFilterModel   │
   │  (apps, in-process)  │         │  (KF6::Runner,       │
   │  filter + rank       │         │   in-process plugins)│
   └──────────┬───────────┘         └──────────┬───────────┘
              └────────────┬───────────────────┘
                           ▼
                ┌──────────────────────┐
                │  UnifiedSearchModel  │
                │  concatenate, expose │
                │  to QML SearchResults │
                └──────────────────────┘
```

`AppFilterModel` runs against the local `.desktop` index (`AppModel`).
`RunnerFilterModel` wraps `KRunner::ResultsModel` for non-app hits
(calculator, unit conversion, file search, web shortcuts, …). A runner row
that points at a `.desktop` file whose desktop file ID is a visible app's
storage id is dropped as that app's copy; other rows - a window or a file named
like an app, another build of an app with the same name - stay.
`UnifiedSearchModel` is a thin concatenator — it does not re-rank.

## Design goal

When you open the launcher, you probably want to launch an app. The pipeline is
tuned for that single objective: type as few characters as possible, see
the app you mean at the top, hit Enter. Everything below — tier ordering,
word-boundary discrimination, the inviolate endpoints, the optional
frecency tiebreak — exists to put the right app on top with the shortest
possible input.

## Federate, not replicate

App search is the part AppGrid owns end-to-end — local in-process matching
against the `AppModel` cache with the tiered ranking described below. For
everything KRunner already does well (calculator, unit conversion, file
search, bookmarks, web shortcuts, …) we federate: KRunner stays sovereign
over its own results, and `UnifiedSearchModel` concatenates them below the
app block (with duplicates filtered).

The split is intentional. Replicating KRunner's runner ecosystem in-process
would mean reimplementing dozens of plugins and tracking upstream forever.
Routing app queries through `KRunner::ResultsModel` instead would give up
the per-keystroke responsiveness — our `QSortFilterProxyModel` over the
pre-folded haystack re-evaluates in a tight loop, while KRunner's
`RunnerManager` debounces and fans queries out across multiple async runner
plugins before re-ranking — and the app-specific heuristics this document
covers (tiered relevance, word-boundary discrimination, mime-default boost,
inviolate tier endpoints).

KActivities is used for ranking, not for everything. AppGrid broadcasts
every launch via `KActivities::ResourceInstance::notifyAccessed` (so
Kickoff / KRunner / others see AppGrid as a contributing launcher), and the
search frecency tiebreak (on by default) reads back the system-wide ranking
through `KActivities::Stats::ResultModel`. The **Recently Used** row and the
**Most Used** sort, though, come from AppGrid's own history - the recents
and launch counts `LaunchStateStore` keeps in `$XDG_STATE_HOME/appgridstaterc`
- so they list launches made in AppGrid, not those from KRunner or Kickoff.

## AppFilterModel — filter step

`filterAcceptsRow` uses a pre-folded haystack per row (`AppSearch::haystack`):

```
"name\ngeneric\nkw1\nkw2\n…\ncat1\n…\ncomment"
```

The whole haystack is `toCaseFolded()` once. The query
(`AppSearch::Query::of`) is trimmed, case-folded and split into words; a row
matches when **every word** appears somewhere in the haystack, as typed or as
its singular (`SearchRanking::singularize`: "games" finds `Game`). So a
trailing space changes nothing, and "kate editor" finds Kate by name and
generic name together. A row that matches *anywhere* (name, generic name,
keyword, category, comment) is in the result set even when it ends up at the
bottom of the ranking. The install source is not searched: "System" is on
nearly every app, so "sys" matched them all.

## AppFilterModel — relevance ranking

`AppRanking::rowScore` asks `AppSearch::relevance(index, query)`, which reads
the row's text roles and hands them to the pure `SearchRanking::relevance(...)`
(`src/searchranking.cpp`). That assigns each row one tier (lower number =
better). A row takes the better tier of the query and its singular; when the
whole query matches no field but its words do (several words found apart), the
row ranks by its weakest word. The tiers, in order:

| Tier | Where                                          | Example: query `ter`            |
|------|------------------------------------------------|----------------------------------|
| 0    | name starts with query                         | **Ter**minal                    |
| 1    | word-boundary substring in name                | VLC Media **Player** for "media" |
| 2    | word-boundary substring in generic name (or in `Comment` if `GenericName` is empty) | **Terminal** Emulator |
| 3    | keyword contains query, **or** any category contains it (e.g. `Game`, `ArcadeGame`, `OfficeApp`) | `terminal` keyword on Ghostty; `Game` category for an unnamed strategy app |
| 4    | mid-word substring in name, or any other hit in generic name or `Comment` (a `Comment` hit beside a `GenericName`, a mid-word one) | ghostwri**ter**, boos**ter**; Kate for "advanced" (`Comment=Advanced text editor`) |
| 5    | no match (filtered out)                        | —                                |

"Word boundary" = position 0, or just after a non-alphanumeric character
(`SearchRanking::containsAtWordBoundary`). This is what stops a query like `ter` from
ranking `ghostwriter` and `Foreground Booster` above the real terminal
emulators.

### Cross-tier comparison

When two rows land in different tiers, the lower tier number wins — with one
exception: **promotion**. A row may climb exactly one tier when it beats the
other on the in-tier key (below) - so a frequently used generic-name match
outranks a never-launched name match (`SearchRanking::compare`):

```cpp
if (!endpointInvolved && !keywordVsGenericBoundary && std::abs(a.relevance - b.relevance) <= 1) {
    if (const int inTier = compareInTier(a, b); inTier != 0) {
        return inTier;
    }
}
return a.relevance < b.relevance ? -1 : 1;
```

Only the **tier 1 ↔ tier 2** boundary (name word-boundary ↔ generic name)
promotes. Every other one is closed:

- **Tier 0** (prefix) — must always win. A heavily-used `Spotter` never
  beats a never-used `Terminal` for query `ter`.
- **Tier 4** (mid-word fallback) — must always lose. A heavily-used
  `ghostwriter` never beats a generic/keyword hit for query `ter`.
- **Tier 2 ↔ Tier 3** (generic/Comment ↔ keyword/category) — blocked.
  Keywords are a marketing tag bag (Discover lists "games" alongside "snap"
  and "addons"); generic name and Comment are semantic signals. A heavy
  keyword match shouldn't leap past them via launch count.

### Within-tier tiebreaks

`compareInTier`, top to bottom:

1. **Favourite** — starred in AppGrid's favourites.
2. **Role default** — the default browser, mail client, file manager or
   terminal.
3. **Usage** — launch count, or the frecency score (see below); higher first.
4. **Mime default** — the `mimeapps.list` default for some type.
5. **Name** — `AppRanking::compareNames`: case-folded, runs of digits by their value ("Qt 6" before "Qt 10"), the rest by `QString::localeAwareCompare` per run.

## Frecency option (on by default)

The Search config offers *"Prefer frequently-used apps in search results
(KActivities)"*. When on, `FrecencyProvider` runs a
`KActivities::Stats::ResultModel` query (`UsedResources | HighScoredFirst
| Agent::any() | Type::any() | Activity::any()
| Url::startsWith("applications:") | Limit(200)`) and emits a
`storage-id → rank` map. `Activity::any()` makes it usage across all
activities, not the current one's.

In the search sort (`AppRanking`), when the toggle is on **and** the map is
populated, the frecency score replaces the launch count as the usage in
*both* the promotion and the in-tier order — same code path, time-weighted
input:

```cpp
const bool frecency = m_useFrecency && !m_frecency.isEmpty();
// ...
SearchRanking::ResultRank{s.relevance, frecency ? m_frecency.value(s.sid, 0) : s.launchCount,
                          s.isFavorite, s.isPreferred, s.isDefault};
```

(The launch counts come from `LaunchBookkeeping` — `src/launchbookkeeping.cpp`
— owned by `LaunchStateStore`, which holds the hidden and recent lists and
the counts. Favourites are KActivities links; the apps already seen for the
new-app badge are `NewAppsTracker`'s.)

If the toggle is off, or the KAStats query has not yet populated, the
ranking is bit-for-bit identical to the no-frecency path.

The grid sort deliberately stays off this (#95): the grid is for visual
scanning where stable, predictable ordering matters more than "what I used
lately". Search is already heuristic, so a frecency tiebreak fits the
spirit; the grid is not.

## Layering / decoupling

```
config searchUsesFrecency ──► AppGridController (setConfig: follows
                              AppGridConfig's searchUsesFrecencyChanged)
                                              │
                                              ▼
                                   setSearchUsesFrecency(bool)
                                              │
                          ┌───────────────────┴───────────────────┐
                          ▼                                       ▼
                AppFilterModel                            FrecencyProvider
                .setSearchUsesFrecency(bool)              .setEnabled(bool)
                .setFrecencyScores(QHash…)  ◄──scoresChanged─┘
                                                (KActivities ResultModel)
```

- `AppFilterModel` knows nothing about KActivities — it consumes a plain
  `QHash<QString,int>`.
- `FrecencyProvider` knows nothing about `AppFilterModel` — it produces a
  `QHash<QString,int>`.
- `AppGridController` is the composition root: owns both, wires them, exposes
  one `Q_INVOKABLE` for QML.

This is why `test_search_ranking` can exercise the frecency tiebreak with
nothing more than `setFrecencyScores({...})` and `setSearchUsesFrecency(true)`
— no KActivities runtime needed.

## Test coverage

`tests/test_search_ranking.cpp` covers every rule above:

- Matching (`trailingSpaceKeepsTheRanking`,
  `pluralQueryRanksTheAppByItsSingular`, `pluralQueryReachesSingularCategory`,
  `categoryMatchLandsInTier3`).
- Tier ordering (`prefixBeatsSubstring`, `substringBeatsGeneric`,
  `genericBeatsKeyword`, `wordBoundarySubstringBeatsMidword`,
  `midwordSubstringCannotBeatGeneric`).
- Promotion (`mostUsedJumpsOneTierUp`, `mostUsedCannotJumpTwoTiers`,
  `zeroCountDoesNotCrossTier`, `launchCountStillBeatsDefaultAcrossTiers`).
- Closed boundaries (`mostUsedCannotDethronePrefix`,
  `midwordSubstringStaysBelowKeywordEvenWhenUsed`,
  `keywordCannotLeapPastGenericMatch`).
- In-tier order (`favoriteRanksFirstInTier`, `roleDefaultBeatsUsageInSameTier`,
  `usageBeatsMimeDefaultInSameTier`, `launchCountTiebreaksWithinTier`,
  `defaultAppBeatsNonDefaultInSameTier`, `launchDuringSearchReorders`,
  `emptySearchUsesAlphabetical`).
- Frecency substitution (`frecencyTiebreakReplacesLaunchCount`,
  `frecencyFallsBackToLaunchCountWhenMapEmpty`).
- The comparator itself (`compare_rules`, `compare_isStrictWeakOrdering`,
  `compare_terminalSearch`).

The extracted units are also tested directly: the pure tier logic
(`relevance_classifiesEachTier`, `singularize_rules`,
`containsAtWordBoundary_rules`, `completionWord_rules` in the same file) and the launch state in
`tests/test_launchbookkeeping.cpp` (hidden and recent lists, counts).
