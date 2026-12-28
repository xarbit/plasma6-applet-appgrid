# Search pipeline

> **Applies to AppGrid 2.0 and later** (Plasma 6.8+). AppGrid 1.9.x is
> documented on its `maintenance/1.9.x` branch.

How AppGrid turns a string in the search bar into the ranked list the user
sees. Reflects the code in `src/apps/appfiltermodel.cpp`, `src/apps/appsearch.cpp`,
`src/apps/appranking.cpp`, `src/apps/searchranking.cpp`, `src/apps/searchterms.cpp`, `src/search/runnerfiltermodel.cpp`,
`src/search/unifiedsearchmodel.cpp`, `src/usage/appusage.cpp` (the usage scores, see
[usage.md](usage.md)), `src/search/runnerservice.cpp` (the debounce and its
leading edge) and `src/search/searchselection.cpp` (which row is selected).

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

KDE's search costs memory only while it is used. `RunnerService` makes the
`KRunner::ResultsModel` - and with it the runner manager - for the first
query, and lets it go, every runner it loaded with it, a minute after the
last query (`RunnerService::ReleaseAfterMs`) - not while a search shows its
results; once the field is cleared, as the launcher's close clears it - or
at once when it is switched off (*General → Optional Features*, the
`useExtraRunners` key). `UnifiedSearchModel` reads the runner roles again
each time the results come back. Which runners load is
the user's choice in *System Settings → Search*, as for Kickoff; the Search
page's "Configure Search Plugins…" opens it.

## Design goal

When you open the launcher, you probably want to launch an app. The pipeline is
tuned for that single objective: type as few characters as possible, see
the app you mean at the top, hit Enter. Everything below — tier ordering,
word-boundary discrimination, the inviolate endpoints, the optional
frecency tiebreak — exists to put the right app on top with the shortest
possible input.

**Predictable**, so that muscle memory works: the same letters bring the
same app first, for reasons the user can see - its name, what it calls
itself, the default apps, the favourites. **Few keys**: a word's first
letters are enough, and the completion shows what Enter starts. Use only
breaks ties between equal matches; two apps used about as often may still
trade places. Steadier use (a margin before two apps swap) is an idea for
2.1, not a promise of this one.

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

KActivities is the one record of use (#242). AppGrid reports every launch
via `KActivities::ResourceInstance::notifyAccessed`, as Kickoff and KRunner
do, and reads the use of every launcher back: the search's usage tiebreak
(on by default), the **Most Used** sort and the **Recently Used** row all
come from it, so a launch from KRunner, Kickoff or the task manager counts
too. AppGrid keeps no launch history of its own. How the scores are read,
and the kactivitymanagerd quirks they work around, is in
[usage.md](usage.md).

## AppFilterModel — filter step

`filterAcceptsRow` uses a pre-folded haystack per row (`AppSearch::haystack`):

```
"name\ngeneric\nkw1\n…\nuntranslated…\nkind…\ncat1\n…\ncomment\nborrowed…"
```

Beside the app's own texts, three kinds of word, all read from the
installed `.desktop` files - no word list (`src/apps/searchterms.cpp`):

- **Untranslated** (`searchTerms`): the untranslated `Name`, `GenericName`
  and `Keywords` the translated ones lack, read only under a non-English
  desktop - "console" finds Konsole under German.
- **Kind** (`kindTerms`): the app's specific freedesktop categories split
  into words - `Email`, `Terminal Emulator`, `Web Browser`. Main categories
  (`System`, `Office` …), toolkit markers (`KDE`, `Qt` …), `X-…` and
  categories that say where an app belongs (`Core`, `TrayIcon` …) are not
  kinds.
- **Borrowed** (`relatedTerms`): the keywords, generic names and
  untranslated words of the other apps of the same specific kind, never an
  app's name, translated or not; a kind of more than twelve apps shares
  nothing. "console" finds Ghostty through Konsole.

The haystack also holds its text without hyphens ("email" finds "E-Mail")
and the words that name the app run together ("webbrowser" finds "Web
Browser"; not the description, whose words would run on into nonsense).

The whole haystack is `toCaseFolded()` once. The query
(`AppSearch::Query::of`) is trimmed, case-folded and split into words; a row
matches when **every word** appears somewhere in the haystack, as typed or as
its singular (`SearchRanking::singularize`: "games" finds `Game`). So a
trailing space finds the same rows, and "kate editor" finds Kate by name and
generic name together. The space does change the ranking: it says the last
word is whole, so a row that has it nowhere as a whole word - as written,
without hyphens or run together - ranks mid-word ("file " puts Dolphin's
"File Manager" before Filelight). A row that matches *anywhere* (name, generic name,
keyword, category, comment) is in the result set even when it ends up at the
bottom of the ranking. The install source is not searched: "System" is on
nearly every app, so "sys" matched them all.

## AppFilterModel — relevance ranking

`AppRanking::rowScore` asks `AppSearch::relevance(index, query)`, which reads
the row's text roles and hands them to the pure `SearchRanking::relevance(...)`
(`src/apps/searchranking.cpp`). That assigns each row one tier (lower number =
better). A row takes the better tier of the query and its singular - which gives no better than tier 2, being a guess ("files" finds Dolphin's "File Manager", but "press" never a name prefix "Presage"); when the
whole query matches no field but its words do (several words found apart), the
row ranks by its weakest word. The tiers, in order:

| Tier | Where                                          | Example: query `ter`            |
|------|------------------------------------------------|----------------------------------|
| 0    | name starts with query                         | **Ter**minal                    |
| 1    | word-boundary substring in name                | VLC Media **Player** for "media" |
| 2    | word-boundary substring in generic name (or in `Comment` if `GenericName` is empty), or in a kind word | **Terminal** Emulator; Thunderbird for "email" (`Email`) |
| 3    | word-boundary hit in a keyword, an untranslated word or a category's name as the menu shows it (e.g. "Games", "Office"), in `Comment` beside a `GenericName`, in the words run together, or in a borrowed word | `terminal` keyword on Ghostty; Zed for "code" (`Comment=…code editor`); Ghostty for "console" (borrowed) |
| 4    | any other (mid-word) hit, in any field; and a row without the last word as a whole word when a space follows it | ghostwri**ter**, boos**ter**; a terminal for "ulator" |
| 6    | no match (filtered out)                        | —                                |

Tier 5 (`TierRelated`, a borrowed word) is ranked as tier 3 with a
*borrowed* mark: as good a match as the lender's own word. Each field is
matched as written and without its hyphens; the better tier counts.

"Word boundary" = position 0, or just after a non-alphanumeric character
(`SearchRanking::containsAtWordBoundary`). This is what stops a query like `ter` from
ranking `ghostwriter` and `Foreground Booster` above the real terminal
emulators.

### Cross-tier comparison

When two rows land in different tiers, the lower tier number wins — with one
exception: **promotion**. A row may climb exactly one tier when it beats the
other on the in-tier key (below) - so a frequently used generic-name match
outranks a never-used name match (`SearchRanking::compare`):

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
  keyword match shouldn't leap past them by use.

### Within-tier tiebreaks

Top to bottom. 1-5 are `compareInTier`, which also decides the promotion
over a tier above; 6 and 7 only order equal matches; 8 is the caller's last
word.

1. **Role default** — the default browser, mail client, file manager or
   terminal: who types "file" or "web" means the one KDE opens.
2. **Favourite** — starred in AppGrid's favourites.
3. **Usage** — the KActivities score, when the setting below is on; higher
   first.
4. **Evidence** — how many of the app's texts say the query at a word's
   start (name, generic name, its categories, keywords, description,
   borrowed words; each once), in bands: one, two or three, four and more.
   With nothing of the user's to tell them apart, Dolphin (four) goes before
   an app with "File Transfer" in its categories (one). Evidence is part of
   the in-tier key, so it may also lift a generic-name match one tier over a
   word of a name: Kate before "Menu Editor" for "editor".
5. **Mime default** — the `mimeapps.list` default for some type.
6. **Made for the desktop** — its `Categories` name the running desktop
   (`XDG_CURRENT_DESKTOP`): System Settings before a GTK app's for
   "settings". Only between equal matches, never to lift one over a tier:
   "music" does not put a KDE player before an app named for it.
7. **Own word** — the app that says the matched word of itself before one
   that only borrows it: "console" puts Konsole before Ghostty when nothing
   above tells them apart, not the alphabet.
8. **Name** — `AppRanking::compareNames`: case-folded, runs of digits by their value ("Qt 6" before "Qt 10"), the rest by `QString::localeAwareCompare` per run.

## Compared with KRunner's app search

KRunner still finds everything that is not an app (files, calculations,
plugins); for apps AppGrid ranks its own list. What KRunner's services
runner does, as its source shows (plasma-workspace `servicerunner.cpp`,
KRunner `resultsmodel.cpp`, December 2026), and what AppGrid does instead:

| | KRunner (services runner) | AppGrid |
|---|---|---|
| Fields searched | Name (translated and untranslated), GenericName, Keywords (each query word must start a keyword), Categories (queries of five letters or more), jump-list actions | Name, GenericName, Keywords, the description (`Comment`), the English `Name`, `GenericName` and `Keywords` under another language, the app's own categories as words ("Email", "Terminal Emulator"), the menu categories, and words borrowed from apps of the same kind |
| Scoring | One fuzzy score (how alike the words are) weighted per field: name 100, untranslated name 75, generic name 50, keywords 25; typos tolerated | Tiers by where and how the word is found (name start, a word of the name, generic name or kind, keyword or description, mid-word), no typo tolerance: typing on narrows |
| Default apps | Not considered | The default browser, file manager, terminal and mail client go first among equal matches |
| Favourites | Favourite *plugins* order the groups; no favourite apps | Then starred apps |
| Use | Recorded, but not used for the order | Then the apps started more often |
| How much of an app says it | Not considered | Then the app that says the word in more of its texts (name, description, keywords...) |
| A tie | No rule | The default for some file type, then the app made for the running desktop (System Settings before a GTK app's), then the app's own word before a borrowed one, then the name |
| Over a better match | - | Default, favourite, use or more texts may put an app that describes itself with the word ("Web Browser") before one with the word inside its name; never before a name that starts with it |
| Plurals, hyphens, words run together | The query is split on spaces only | "files" finds "File Manager", "email" finds "E-Mail", "webbrowser" finds "Web Browser" |
| A space after the word | Ignored | The word is whole: "file " is "File Manager", not "Filelight" |
| Completion | Earlier queries that start with the text (KRunner's history) | The top result's own word, so Tab takes what Enter starts |

Two things KRunner does that AppGrid does not: it forgives typos, and it
finds an app by its actions ("New Private Window"). AppGrid matches what is
typed, so that typing more always narrows.

### On a fresh system

A new user: no favourites, nothing started yet, the default apps set to
Falkon, Dolphin, Konsole and KMail. The same system for both (Plasma 6.8,
distribution packages), KRunner's app search alone, December 2026. What
each puts first:

| Typed | KRunner | AppGrid | Why AppGrid picks it |
|---|---|---|---|
| `file` | Filelight | Filelight | Its name starts with the word |
| `file ` (with a space) | Filelight | Dolphin | The space ends the word: Dolphin is a "File Manager", Filelight only starts with "file" |
| `files` | KFind | Dolphin | A "File Manager", and the default file manager |
| `web` | Lemonade Web App | Falkon | A "Web Browser", and the default browser |
| `browser` | Vivaldi | Falkon | The default browser |
| `editor` | Octopi Repository Editor | Kate | Kate calls itself a "Text Editor" in several of its texts; that outweighs "Editor" in another app's name |
| `text` | KDE Connect SMS | Kate | It calls itself a "Text Editor" |
| `email` | Sieve Editor | KMail | The default mail client |
| `mail` | KMail Import Wizard | KMail | The default mail client |
| `settings` | Print Settings | System Settings | Both have the word in their name; System Settings is the KDE app |
| `terminal` | Konsole | Konsole | Both right: the default terminal |
| `calc` | KCalc | KCalc | Both right |

### After some use

Three things of the user's own decide between apps that match equally well,
in this order:

1. **Default app** - the web browser, mail client, file manager or terminal
   set in System Settings, Default Applications.
2. **Favourite** - starred in AppGrid.
3. **Use** - how often and how lately the app was started.

They may lift an app that describes itself with the word ("Web Browser")
over one with the word inside its name, but never over a name that starts
with it. KRunner uses none of them, so its results stay
as above.

The same system, for a user made up for this table: Kate and Ghostty
starred; Neovim, Gwenview, Vivaldi and System Settings started often. The
first two results:

| Typed | AppGrid, fresh | AppGrid, after use | What changed it |
|---|---|---|---|
| `photo` | digiKam, showFoto | **Gwenview**, digiKam | Gwenview is started often |
| `se` | Emoji Selector, KDevelop | **System Settings**, Emoji Selector | System Settings is started often |
| `editor` | Kate, KWrite | Kate, **Neovim** | Kate is a favourite and stays first; Neovim is started often |
| `web` | Falkon, Lemonade Web App | Falkon, **Vivaldi** | Vivaldi is started often; Falkon stays first as the default browser |
| `terminal` | Konsole, Ghostty | Konsole, Ghostty | Ghostty is a favourite, but Konsole is the default terminal |

A favourite or often used browser, mail client, file manager or terminal
goes before the others that match as well once it is made the default app -
then every link and "Open Terminal" on the desktop opens it too.

### While typing

The first letters, fresh system:

| Typed | KRunner | AppGrid | Why AppGrid picks it |
|---|---|---|---|
| `te` | Marknote | Konsole | A "Terminal emulator", and the default terminal |
| `we` | Gwenview | Falkon | A "Web Browser", and the default browser |
| `bro` | Vivaldi | Falkon | The default browser |
| `ed` | Octopi Repository Editor | Kate | As for `editor` |
| `mai` | KMail Import Wizard | KMail | The default mail client |
| `internet` | (no app; its System Settings plugin shows "Wi-Fi & Networking") | KMail | In the Internet menu, and a default app. So is Falkon; KMail's desktop file is marked as a KDE app, Falkon's is not |

AppGrid puts first the apps with a word that starts with these letters,
best the words an app uses for itself, so the right app is there before the
word is typed out. KRunner scores how alike the letters are, typos
included.

## Prior art

Little of this is new; most parts have a name in search engineering. Where
AppGrid stands, and where it goes its own way:

| AppGrid | Known as | Also in |
|---|---|---|
| Tiers by where the word is found; each next rule only breaks a tie | Tie-breaking (lexicographic) ranking: a cascade of criteria | Algolia's ranking; GNOME Shell (`g_desktop_app_info_search` groups apps by field and kind of match, the shell orders a group by use) |
| Use by how often and how lately | Frecency | Firefox's address bar; KActivities itself |
| Default app and favourite first | A static rank or prior: a weight that does not depend on the query | App stores, web search |
| How many of an app's texts say the word | Field weighting, a coarse BM25F: several fields counted together | Lucene, Elasticsearch |
| "files" finds "File" | Light stemming, the "S stemmer" (Harman, 1991) | Most search engines |
| Words borrowed from apps of the same kind | Document expansion: a document gains the terms of similar ones | Research (doc2query); rare in launchers |
| Hyphens dropped, words run together | Normalisation | Everywhere |
| Completion from the top result | Inline autocomplete of the best match | Spotlight, Alfred, browser address bars |
| A space ends the word | Token completion in query suggestions | Web search suggestions; rare in launchers |

Where AppGrid differs on purpose:

- **A lift over one tier.** Default, favourite, use or more texts may put
  a generic-name match before a word of a name (Kate before "Menu Editor").
  Cascades such as Algolia's keep every tier hard. Pairwise exceptions can
  make an order contradict itself (A before B before C before A); the
  closed boundaries keep it one order, and `compare_isStrictWeakOrdering`
  checks it.
- **No typo tolerance.** Most search forgives typos, KRunner included.
  AppGrid does not, so that typing more always narrows. A common middle way
  - one typo from five letters on, ranked last - is left for later.
- **No learning per query.** Many launchers remember which app was picked
  for which letters. AppGrid does not: the same letters give the same order
  until the apps themselves or their use change. More predictable, slower to
  adapt - an app used often but found only by a borrowed word (Haruna for
  "video") stays below an app with the word in its name.
- **Plurals.** The singular is the word without a final "s" ("ss" kept):
  right for English, French or Spanish, not for German plurals ("Dateien").

## Usage option (on by default)

The Search page offers *"Often used apps first"* (shown while the usage
history is on). The scores come from `AppUsageProvider` (one per process,
in `AppGridCore`, while the usage history is on) as a `storage-id → rank` map, best used highest; how it
reads and orders them is in [usage.md](usage.md). They follow the
favourites' activity setting: every activity's use, or the current one's.

In the search sort (`AppRanking`) the score is the usage in *both* the
promotion and the in-tier order. With the option off, no row has any usage;
the other tiebreaks apply unchanged.

```cpp
SearchRanking::ResultRank live = s.rank;
live.usage = m_useFrecency ? m_frecency.value(s.sid, 0) : 0;
```

The option affects search only. The **Most Used** grid sort always orders
by the same scores - that is what it is (#95, closed by #242); the
alphabetical sort and the categories never use them.

## Layering / decoupling

```
config searchUsesFrecency ──► AppGridController::setConfig
                                     │
                                     ▼
                       AppFilterModel.setSearchUsesFrecency(bool)

AppUsageProvider (AppGridCore) ──scoresChanged──► ControllerFeatures
  (KActivities ResultSet)                               │
                                                        ▼
                                     AppFilterModel.setFrecencyScores(QHash…)
```

- `AppFilterModel` knows nothing about KActivities — it consumes a plain
  `QHash<QString,int>`.
- `AppUsageProvider` knows nothing about `AppFilterModel` — it produces a
  `QHash<QString,int>`.
- `ControllerFeatures` wires them: it pushes the scores into the
  controller's filter model when they change; `AppGridController` sets the
  setting's flag beside them.

This is why `test_search_ranking` can exercise the usage tiebreak with
nothing more than `setFrecencyScores({...})` and `setSearchUsesFrecency(true)`
— no KActivities runtime needed.

## Test coverage

`tests/test_search_ranking.cpp` covers every rule above; the trailing
space's whole word is in `tests/test_appsearch.cpp`
(`aSpaceAfterTheWordMeansTheWholeWord`,
`aSpaceAfterTheWordFindsEveryFormOfIt`):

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
- The setting (`usageTiebreakFollowsTheSetting`).
- The comparator itself (`compare_rules`, `compare_isStrictWeakOrdering`,
  `compare_terminalSearch`).

The extracted units are also tested directly: the pure tier logic
(`relevance_classifiesEachTier`, `singularize_rules`,
`containsAtWordBoundary_rules`, `completionWord_rules` in the same file); the
scores themselves in `tests/test_frecency_scoring.cpp` and, against a real
kactivitymanagerd, `tests/test_usageproviders.cpp`.
