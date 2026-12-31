<!--
SPDX-FileCopyrightText: 2026 AppGrid Contributors
SPDX-License-Identifier: GPL-2.0-or-later
-->

# App usage: Recently Used and Most Used

> **Applies to AppGrid 2.0 and later** (Plasma 6.8+). AppGrid 1.9.x keeps
> its own recents and launch counts, in the widget's settings; see its
> `maintenance/1.9.x` branch.

Where AppGrid learns which apps were used, how much and last, and what it
does about the quirks of that source. Reflects the code in
`src/usage/appusage.cpp`, `src/usage/usedapps.cpp`, `src/usage/frecencyscoring.cpp`,
`src/common/kastatsresources.cpp`, `src/usage/recentappsmodel.cpp`, `src/usage/newappstracker.cpp`, `src/system/launchservice.cpp`
and `package/contents/ui/views/GridPanel.qml` (`resetState`).

## Switched off: "Usage history"

*General - Optional Features - Learn from app usage* off, AppGrid neither reads nor writes
any of it: no Recently Used row (its settings go), no Most Used sort (the
sort setting goes; a stored Most Used shows alphabetical, and comes back
with the switch), no ranking by use in the search, no *Forget*, and its
own launches are not reported to KActivities (`LaunchService::setReportsUse`).
What kamd keeps is left as it is. The recents and scores queries run only
while a launcher holds the history (`AppGridCore::usageHistory()`). Every
AppGrid front end reads the same settings (`appgridrc`), but each view
follows a change on its own, one after the other: the history stays until
the last view in the process lets go.

The *used* query - which apps were ever used - is not the history's: it
belongs to the new-app badge and follows that switch. With the history
off and the badge on, starting a new app from AppGrid no longer clears its
badge; starting it elsewhere (KRunner, Kickoff, the task manager) still
does.

*New app badges* off, neither the *used* query nor the tracker of new apps
runs (`AppGridCore::newApps()`, held by the launchers that show the badge).
The last launcher to switch it off forgets what the tracker saw
(`NewAppsTracker::forget`): on again, what is installed then counts as
seen, and only apps installed from then on get the badge (owner,
2026-12-20). A launcher merely closed forgets nothing. What it saw is in
the state file every AppGrid process shares; the settings are shared too,
so the daemon and a Panel widget switch it off together, and the first
to forget leaves the other an empty list - the same fresh start.

## One record: KActivities

Since #242 AppGrid keeps no launch history of its own. kactivitymanagerd
("kamd", Plasma's activity service) records the use of apps and files for
the whole desktop in an SQLite database
(`$XDG_DATA_HOME/kactivitymanagerd/resources/database`); KActivities Stats
("KAStats") is the library that queries it. Kickoff, KRunner, the task
manager (`libtaskmanager`), Dolphin and AppGrid all write to it.

AppGrid reports each launch the way Kickoff does
(`LaunchService` → `KActivities::ResourceInstance::notifyAccessed`):
the resource `applications:<storage-id>` (`…?action=<name>` for a jump-list
action) under the agent `dev.xarbit.appgrid`. kamd keeps one row per
activity, agent and resource, with a score that decays with time. A
`.desktop` file the menu does not list, run as an application, is recorded
by KService's storage id of it, its path (`applications:/…/x.desktop`), as
Kicker and Kickoff record it; read back, it keeps the scheme
(`FrecencyScoring::appIdOf`, the favourites' `AppUrl::stripScheme`), so the
recents and the favourites know it as one app, not as the document at that
path. Documents and links are not recorded.

So a launch from KRunner, Kickoff or the task manager counts in AppGrid
too, and an app AppGrid starts counts in theirs. Without kamd the usage is
empty - no recents, Most Used falls back to names, no new-app clearing -
as in Kickoff.

The old `recentApps` list and `[LaunchCounts]` group are deleted from
`appgridrc` and `appgridstaterc` on the first start (`LaunchStateStore::migrate`);
they are not moved into KActivities.

## What AppGrid reads

Three KAStats queries over the `applications:` resources of every agent
(`Agent::any()`), each in the part that needs it, which exists only while
its switch is on (`AppGridCore::usageHistory()`, `newApps()`): `AppUsage`
is the history the views see, filled by `AppUsageProvider`; `UsedApps`,
filled by `UsedAppsProvider`, is the badge's, owned by `NewAppsTracker`:

| What | Query | Read | Used by |
|------|-------|------|---------|
| **used** - every app ever used | `HighScoredFirst`, all activities, limit 1000 | live (`KAStatsResources`), while a launcher shows the badge | the new-app badge: a used app is no longer new (`NewAppsTracker`) |
| **recent** - most recent first | `RecentlyUsedFirst`, limit 100 | live (`KAStatsResources`), with the history on | the Recently Used row (`RecentAppsModel`) |
| **scores** - how much lately | `HighScoredFirst`, limit 200 | on open (`KAStats::ResultSet`), with the history on | the Most Used sort; the search's usage tiebreak ([search-pipeline.md](search-pipeline.md)) |

The recents and the scores follow the favourites' activity setting
(Settings → Favorites & Recent → Activities: *Each activity has its own*): off, every activity's use
(`Activity::any()`); on, the current activity's (`Activity::current()`).
The used apps span every activity either way.

A KAStats `ResultModel` loads 50 rows and the rest only when a view asks
for more; `KAStatsResources::fetchAll` loads them all, or an app used long
ago would be taken for unused (#243).

### Apps, not resources

`FrecencyScoring` turns resources into apps:

- A jump-list action counts for its app (`AppActionId::parse`).
- A KDE app has two common storage ids, `org.kde.kate.desktop` and
  `kate.desktop`, and launchers of different eras recorded either. The
  scores and the used set index both (`otherKdeSpelling`); the recents list
  each app once, and `RecentAppsModel` shows it under the menu's id.
- Anything not `applications:` is skipped.

The scores reach the views as ranks - `storage-id → n` for the best of n
apps, down to 1 - not as kamd's raw values (`scoresFromResources`).

### The Recently Used row

`RecentAppsModel` takes the recent apps in order and leaves out those not
installed, hidden in AppGrid, already listed, and - with *Leave out favorites*
on - the favourites. *As many as fit*, or a number of apps, limits the row
(default: as many as fit). It follows KActivities live.

The row shows above All, with either sort - the last used are not the most
used - and in the category folders at the top level only; never under a
category's tab, in an open folder or while searching. It is the
favourites' instead when the launcher starts on them, when *All
Applications tab* is switched off (General - Optional Features), and in the category
sections, which have no All; with neither All nor the favourites there is
no row (`Features.qml`, `recentsrow.js`).

## kamd's quirks, and what AppGrid does about them

Found by hand testing #242, checked on a private kamd (`tests/run-with-activities.sh`)
and on a copy of a real database. KAStats sorts by what kamd stores, so
these show in any launcher that does: Kickoff's *Frequently Used* uses the
same library.

### 1. A score is only brought up to date when its app is used

kamd decays a row's score (`e^(-days/32)`) only when that row gets a new
event. The other rows keep the score they had then: an app not used since
October still held 30.68, more than one used daily. KAStats sorts by the
stored value; its own source has a TODO about it.

The visible effect was backwards: launching an app decayed *its* score to
today, plus one for the launch, and it often fell below apps left for weeks.

**Workaround** - `FrecencyScoring::byScoreNow` orders the rows as if every
score were decayed to now. Decaying all by the same factor needs no clock:

```
score · e^(-(now - lastUpdate) / T)   ranks as   log(score) + lastUpdate / T
```

with T = 32 days, kamd's rate. KAStats sums a resource's rows over agents
and reports their latest update, so the sum counts as of then - an
approximation where one agent's row is old and another's new.

### 2. A live update replaces the sum with one agent's score

The `ResultModel` reads an app's score as the sum over its rows (one per
agent). When kamd reports a new use, the model updates the row with the
score of *that agent's* row alone. Dolphin, used a lot from the task manager
(12.42), fell to the bottom on its first launch from AppGrid: its new
AppGrid row scored 0. Reproduced on a private kamd: 1.72 before, 0 live,
1.72 when read again.

**Workaround** - the scores are not a live model. `AppUsageProvider`
reads them with a `KAStats::ResultSet`, one SQL query over the stored
sums (about 0.5 ms for 130 apps).

### 3. kamd scores a use late, and a new row's first use not at all

A launch reaches the score only after kamd processes it, often seconds
later; the first use of a new row (agent and app) is not counted - the row
starts at 0. A newly installed app, launched once, ranked below every app
ever used.

**Workaround** - `byScoreNow` counts a score of 0 as one use at the row's
time, what kamd means a launch to add. It fades with age like any other.

### When the scores are read

Because of 3, a launch that closes the launcher is not yet in the database
when it is opened again a moment later. Reading on every change made the
grid reorder in view as kamd caught up. So the scores are read:

- when the launcher opens, before its first frame
  (`GridPanel.resetState` → `appUsage.refresh()`; the daemon calls it before
  showing its window, the Panel widget when its popup expands);
- when the activity setting changes;
- once at start.

Never while the launcher is seen. A launch counts in Most Used from the
next open on. The used apps and the recents stay live.

All three workarounds only read: kamd's database and the other launchers
keep the stored values.

## Forget

The recents row's context menu has *Forget Application* and *Forget All
Applications*, as Kickoff's. They go through the KAStats API
(`ResultModel::forgetResources`, `forgetAllResources`), so the use is gone
for every launcher, not only AppGrid.

`AppUsageProvider::forget` forgets each resource that is the app: either
spelling and its jump-list actions, among the last scores read and the
recents. The recents drop it at once; Most Used at the next open.

## Tests

- `tests/test_frecency_scoring.cpp` - the pure part: ranks, both spellings,
  actions, the recents list, `byScoreNow`'s decay and its uncounted use.
- `tests/test_usageproviders.cpp`, against a real kamd on a private bus with
  a throwaway home (`run-with-activities.sh`): a launch is used, recent and
  scored from the next open; another launcher's score survives a launch
  from AppGrid (written into the private kamd's database, since kamd
  scores late); Forget and Forget All; more than one batch of used apps;
  the activity setting.
- `tests/test_appidsmodels.cpp` and `tests/test_favoritesmodel.cpp`
  (`recentsCanLeaveOutTheFavorites`) - the recents row: order, spellings,
  hidden, uninstalled, favourites, limit.
- `tests/test_appfiltermodel.cpp` (`mostUsedFollowsTheScores`),
  `tests/test_appranking.cpp`, `tests/test_sort.cpp` - the Most Used sort.
- `tests/test_launchstatestore.cpp` (`migrateDropsTheOwnUsageRecords`) - the
  old records leave.
