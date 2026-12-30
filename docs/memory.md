# Memory

The daemon stays resident, so what it holds while hidden counts more than
what it takes while open. This page says where the memory goes, what
AppGrid does about it, and how to measure it. Rather measure than guess:
several plausible ideas turned out to save nothing.

## The figures

PSS in MB (a page shared by several processes counts by its share), measured
2026-12-21 with one user's real settings and apps on Qt 6.12, Frameworks
6.33 and Mesa 26.3, before and after the measures below:

| State | Before | After |
|-------|-------:|------:|
| Started, never opened | 75 | 70 |
| Open | 141 | 119 |
| Hidden again | 135 | 95 |
| After 15 rounds of searching and settings, hidden | 200 | 136 |

They move with the theme, the apps and the graphics driver, and from run to
run by about 5 MB: compare two builds on the same machine and day, not a
build with this table.

## Where the growth with use goes

After eight rounds of searching and of opening and closing the settings,
a minute after the last (the runners gone), the daemon held about 40 MB more
than before them - and only 5 MB more in use. The rest is freed memory the
process cannot give back: a page stays in memory while one chunk on it is in
use. Walked page by page (measured 2026-12-22):

| Main heap | Hidden, unused | After eight rounds |
|-----------|---------------:|-------------------:|
| In memory | 51 MB | 85 MB |
| In use | 49 MB | 59 MB |
| Freed but held | 2 MB | 27 MB |

Each search and each settings window makes and frees many short-lived
objects; among them a few tens of thousands of small lasting ones are made,
most under 256 bytes, and they end up spread over the pages. Searching alone
grew it by 27 MB, the settings alone by 18 MB, the runners themselves not at
all. It stops growing: 143, 151 and 151 MB after 5, 10 and 15 rounds.

What holds the pages, by the first caller outside Qt's containers and the
allocator (alloctrack, below):

| Held | By |
|-----:|----|
| 3.5 MB | `operator new` with no caller known: code built without frame pointers, AppGrid's own and QML's compiled code among it |
| 3.1 MB | Qt QML: type registrations and bindings, which outlive the engine that made them |
| 2.3 MB | the Union style's element and property data, made for the settings window's controls |
| 1.9 MB | Qt GUI's pixmaps, most of them KSvg's image cache (kept in the process since Frameworks 6.33) |
| 1.5 MB | Qt Core |

Searching alone, the launcher's own live objects hold the pages: the rows'
and tiles' bindings, Kirigami's theme objects, KSvg and the Plasma theme.
Emptying Qt's pixmap cache gives back nothing.

## What a tile costs

Counted and measured in the open launcher (2026-12-22): every QObject of a
delegate, and what the view gives back when it lets go of them (in use, the
`views` scenario):

| | Objects each | In use each | Most of it |
|-|-------------:|------------:|------------|
| A tile of the grid, before | 83 | 144 KB | bindings and object creation; a `Loader` and its `QQmlComponent` for each cue and marker, most never active; the icon's shadow (9 KB) |
| A tile of the grid, now | 74 | 133 KB | one `Loader` for its cue (dragged, folded into, selected, hovered), one for its marker |
| A search result row, before | 127 | 559 KB | the star's and the menu's Plasma `ToolButton`s: KSvg frames, their renderers and textures (1.5 MB in twelve rows), Kirigami theme objects |
| A search result row, now | 63 | 198 KB | the row's own bindings and texts |

The star and the menu are an icon now, where the button would show it; the
button itself is made once the pointer or the keyboard is on the row. The
rows look the same to the pixel.

The category sections make every row, so the list knows where each one
is: their rows differ in height, and a list that makes only the rows near
the view places the others from guesses, corrected as it scrolls (the
recently used row jumped into view and out again). A row far from the view
is an empty frame of its height; only the rows within a screen of the view
hold their tiles. Measured offscreen with 341 apps in 114 rows
(2026-12-30): 8 MB more than making only the rows on screen, where every
row holding its tiles cost 51 MB.

## What AppGrid does

- **No daemon where none is needed.** At login it starts only where Plasma's
  layout has a Launcher widget (`appgrid --at-login`, `LoginStart`; the
  setting *Ready at login*): a Panel widget's launcher is its own popup in
  plasmashell, and the settings are a process of their own. Where it does not
  start at login, the first opening starts it, as KRunner. A Launcher widget
  starts it when it comes - at login, added, or swapped in by Alternatives
  (`StandaloneClient::prewarm`)
  - and it leaves a minute after the last Launcher widget went, once its
  window is closed (`LoginStartWatch`). Where there never was one, it was
  started by the shortcut, and stays.
- **Lets go of the drawing while hidden.** Ten seconds after the window hid,
  `HiddenWindowTrim` releases its scene graph and graphics context, collects
  QML's garbage and hands the freed heap back (`MemoryTrim::now()`). The
  first frame after it comes about 30 ms later. A reopen within the ten
  seconds pays nothing.
- **Two heaps for all threads** (`MemoryTrim::shareHeaps()`, the daemon
  only). glibc gives threads heaps of their own, up to eight for each core,
  and each keeps half-empty pages. That was most of the growth with use:
  the settings' objects, for one, were all freed, and 3 to 4 MB more stayed
  after each opening.
- **One small texture for an icon's shadow** (`IconShadow`), blurred once.
  A `MultiEffect` for each icon kept several textures and render passes.
- **The settings run in a process of their own** (`appgrid --configure`,
  `appgrid-cfg` in a process list, `SettingsProcess`), and everything they held goes back to the system when
  the window closes. In the daemon, each opening left about 2 MB behind, and
  a Panel widget's "Configure" started a whole launcher only to show them:
  after the settings were opened and closed eight times the daemon held
  20 MB more, now 5 (within a run's spread), and none more in use. The
  window opens about 540 ms after the process starts, against 360 to 500 ms
  in a running daemon.
- **Views are built when shown**: a hidden arrangement has no model. Not
  the search's result rows: they stay, about 6 MB, so that the first letter
  typed fills them instead of building them (70 ms without a frame, 28 now).
- **Search runners load with the first search** and go after it
  ([search-pipeline.md](search-pipeline.md)).

In plasmashell - the Panel widget - only the shadow, the views and the
runners, and a trim after the popup closed: the process, its heaps and its windows are Plasma's.

## What was tried and left out

- **The views asleep while hidden**: the grid and the result rows let go
  after the window hid, built again as it shows. With the lighter tiles and
  rows, 5.5 MB less in use but only 2 MB less in memory - the rest stays in
  holes - and the first frame 75 ms after the window shows instead of 43.

- **Fewer cached rows in the grid while hidden**: 2 MB, and reopening took
  20 ms longer.
- **One heap instead of two**: 3 MB less after long use, but every thread
  would wait for every other's allocations.
- **No KRunner runners**: 6 to 12 MB, but the search finds less. The user can
  turn it off.
- **Clearing Qt's pixmap cache**: nothing.
- **Limiting KSvg's cache.** Up to Frameworks 6.32 every process held 16 MB
  of theme cache of its own, thrown away at each start. 6.33 has no such
  cache any more, so a distribution's update saves it, not AppGrid.

## Measuring

    scripts/memory/measure.sh build/bin/appgrid            # a minute
    scripts/memory/measure.sh build/bin/appgrid long       # four

It runs the daemon in a KWin of its own on a private bus, with a copy of
your settings, walks through a scenario and prints a line for each phase:

| Column | Is |
|--------|----|
| heap, arenas | malloc: the main heap and the other threads' |
| JS | QML's garbage-collected heap |
| files | libraries, fonts, caches |
| in use | what the program really holds, by malloc's own count |
| free | freed but held, in address space: what was trimmed counts too |

*In use* that grows with each round is a leak; PSS that grows while *in use*
stays is fragmentation. Who holds it:

    PRELOAD=alloctrack.so scripts/memory/measure.sh build/bin/appgrid walk out
    scripts/memory/heapwalk.py out/2-used.walk

The walk goes through glibc's heaps chunk by chunk and reads which of their
pages are in memory; `alloctrack.so` keeps each block's callers in a table
of its own, outside the heap. Not `heaptrack`: its own data lives in the same
heap, doubled it, and laid the pages out otherwise.

What something holds, by caller: the `views` scenario dumps the live blocks
before and after the grid and the result list let go of their delegates.

    PRELOAD=alloctrack.so scripts/memory/measure.sh build/bin/appgrid views out
    scripts/memory/live.py out/rows-before.live out/rows-after.live

The `type` scenario says how long each key typed and deleted stood the
launcher still; the probe's `census` command counts each delegate's objects.
