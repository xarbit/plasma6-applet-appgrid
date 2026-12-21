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

## What AppGrid does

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
- **The settings window goes when closed**, with its QML engine, and the heap
  is trimmed after it.
- **Views are built when shown**: a hidden arrangement has no model. Not
  the search's result rows: they stay, about 6 MB, so that the first letter
  typed fills them instead of building them (70 ms without a frame, 28 now).
- **Search runners load with the first search** and go after it
  ([search-pipeline.md](search-pipeline.md)).

In plasmashell - the Panel widget - only the shadow, the views and the
runners, and a trim after the popup closed: the process, its heaps and its windows are Plasma's.

## What was tried and left out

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
stays is fragmentation. For who holds it, run a build with debug symbols
under `heaptrack`.
