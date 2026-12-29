<!--
SPDX-FileCopyrightText: 2026 AppGrid Contributors
SPDX-License-Identifier: GPL-2.0-or-later
-->

# Architecture

> **Applies to AppGrid 2.0 and later** (Plasma 6.8+, Wayland only). AppGrid
> 1.9.x is built differently; see its `maintenance/1.9.x` branch.

How AppGrid is put together: its processes, the C++ core they share, and
the QML on top. Reflects the code in `src/core/appgridcore.cpp`,
`src/core/appgridcontroller.cpp`, `src/plugin/appgridplugin.cpp`, `src/standalone/`,
`src/system/plasmoidclient.cpp`, `src/system/standaloneclient.cpp`, `src/state/sharedsettings.cpp`,
`cmake/AppGridTargets.cmake` and `package/`.

## Three front ends, one launcher

| Front end | Plugin id / binary | Where the launcher runs |
|-----------|--------------------|-------------------------|
| **AppGrid Launcher** | `dev.xarbit.appgrid.launcher` | In the daemon. The widget is only the panel icon: activating it toggles the daemon's window over D-Bus, starting the daemon if needed. Its plugin id was `dev.xarbit.appgrid` (the app's) before 2.0; a Plasma update script (`package/updates/`) moves existing widgets. |
| **AppGrid Launcher Popup** | `dev.xarbit.appgrid.panel` | In plasmashell, as the widget's own popup, like Kickoff. |
| **Daemon** | `appgrid` (`src/standalone/main.cpp`) | Its own process, a layer-shell window centred on a screen, like KRunner. Also opened by its global shortcut. |

The daemon runs in its own process so KWin can animate its window with any
open/close effect, as it does KRunner's. It is single-instance: a second `appgrid` forwards its request (Toggle,
ToggleCompact, Configure, each also `…For` a widget; Show, Hide, Quit) to
the running one over D-Bus (`dev.xarbit.appgrid`, `/Standalone`, interface
`dev.xarbit.appgrid.Standalone`) and exits. Where
the build installs the units (`appgrid.service.in`,
`dev.xarbit.appgrid.service.in`), D-Bus activation starts it under systemd
in the session's slice.

Every front end shows the same QML, `GridPanel`, driven by an
`AppGridController`; there is no per-variant copy of the launcher.

## Build targets

| Target | What |
|--------|------|
| `appgrid_core` (`libappgridcore.so`) | Every model, store and service - no Plasma applet dependency. Shared, so the two widgets in one plasmashell load it once. |
| `dev.xarbit.appgrid.launcher`, `dev.xarbit.appgrid.panel` | The two Plasma applets: a thin `AppGridPlugin` over the core, with the QML compiled in as resources. |
| `appgrid` | The daemon (`--daemon`; at login `--at-login`, which starts it only where the setting *Ready at login* wants it, `LoginStart`): `PlasmaWindow` + Plasma's global QML engine (`PlasmaQuick::globalEngine()`) hosting `GridPanel`, the D-Bus surface. With `--configure`, the settings window in a process of its own instead, `appgrid-cfg` in a process list: no launcher, no daemon needed, gone when closed (`SettingsProcess`). |

## The core: shared per process, a controller per view

```
                 process (the daemon, or plasmashell)
  ┌─────────────────────────────────────────────────────────────┐
  │ AppGridCore  - once                                         │
  │   AppModel (one menu scan)        LaunchStateStore          │
  │   ActivityScope                   DefaultAppsProvider       │
  │   while on: FavoritesFeature  AppUsageProvider (history)    │
  │             NewAppsTracker (+ UsedApps)                     │
  └──────────────┬───────────────────────────┬──────────────────┘
                 │                           │
       AppGridController             AppGridController
   (the daemon's window)          (each Panel widget)
     filter + search models,        ...
     the open folder, a drag,
     LaunchService, RunnerService,
     PlasmoidClient, SystemActions
                 │
                 ▼  plasmoidBridge
               GridPanel.qml
```

`AppGridCore` holds what a process knows once: the installed apps, the
hidden apps and the favourites' arrangement, the favourites, the app usage,
the activities. Two Panel widgets in one plasmashell share the core.

The favourites are one part, `FavoritesFeature`: an
`AppGridFavoritesModel` (KActivities links) over a `FavoritesStore`
(AppGrid's order and folders). It is there only while they are switched on
(General - Optional Features): `AppGridCore::favorites()` makes
it for the first controller that asks and it goes with the last that holds
it - every view reads the same settings, but follows a change on its own,
one after the other. Switched off, no KActivities client and no store run;
what is stored stays in KActivities and `appgridrc`.

The usage history (`AppUsageProvider`) and the new-app badge
(`NewAppsTracker`, owning its `UsedApps`) are made the same way: each a
part of its own, made by the core for the first view that asks
(`acquire()`), gone with the last.

`AppGridController` is one view. It owns what a view has of its own - the
search and category filter (`AppFilterModel`, `UnifiedSearchModel`), its
favourites tab (through `ControllerFeatures`: its own `FavoritesGroupedModel`
over the process's `FavoritesFeature` - the open folder, a drag; none with
the favourites off), the category rows, the menu tree's open
path - and the services a view calls: `LaunchService`, `RunnerService`
(KRunner), `PlasmoidClient`, `SystemActions`. QML reaches it as
`plasmoidBridge`. It has no Plasma applet dependency, so the applet and the
daemon drive it alike.

Its share of the switched features is `ControllerFeatures`: it takes or
lets go of the favourites, the usage history and the new-app badge as the
settings say (`apply()`), feeds the view's filter model from them
(favourite ids, scores, new apps), and lets go of them in a set order when
the view goes. `setConfig` reads the settings and hands them on.

`AppGridPlugin` adds only what needs a live applet and corona: the
activation inversion that suppresses the native popup for the center
widget, the in-process Task Manager pin, the containment's screen, the
panel button's appearance, and the one-shot migrations of old settings:
a 1.9 widget's settings and hidden apps go to `appgridrc`, and the keys
2.0 no longer reads leave the widgets too (`ConfigCleanup`).

## The C++ sources

`src/`, by topic, as KDE applications lay theirs out; an include names the
folder, from `src/` (`#include "favorites/favoritesstore.h"`).

| Directory | Holds |
|-----------|-------|
| `common/` | Constants, file and D-Bus names, small helpers, the KActivities query reader: what every layer uses |
| `state/` | Storage: `LaunchStateStore`, hidden apps, the favourites' arrangement and its folder format, the settings every front end shares, migrations |
| `apps/` | The installed apps and any entry (app, file, web link): `AppModel`, `AppFilterModel`, ids, fields, lookup, file and web-link info, ranking and search, the default apps, the hidden-apps list |
| `menu/` | The KDE menu: scan, tree, edits and their store, the category sections |
| `favorites/` | `FavoritesFeature`, `FavoritesStore`, the KActivities favourites, the grouped model, the activity scope |
| `usage/` | The usage history (`AppUsage`), the badge's `UsedApps` and `NewAppsTracker`, the recents |
| `search/` | KRunner (`RunnerService`), the unified search model and its selection |
| `system/` | What acts on the rest of the desktop: launching, Discover, D-Bus clients of the daemon and the widgets, the update check |
| `ui/` | What the QML draws with that QML has no cheap way for: the icons' shadow |
| `core/` | `AppGridCore`, `AppGridController`, `ControllerFeatures`, the QML type registration: what wires the rest together |
| `plugin/` | The Plasma applets: `AppGridPlugin`, the panel popup's size policy |
| `standalone/` | The `appgrid` daemon, its window's placement, and the settings window's own process |
| `dbus/` | The D-Bus interfaces (XML) |

Each layer uses only those listed above it, with one exception: `apps/` and
`menu/` use each other - the app list is built from the menu's scan, and
the menu's views and edits show apps.

## Between processes

What the daemon holds, and how to measure it: [memory.md](memory.md).

The daemon and plasmashell share no memory. What they share lives outside
them, and each process's core follows it:

| What | Where | How a change arrives |
|------|-------|----------------------|
| Settings | `appgridrc`, through the generated `AppGridConfig` (`package/contents/config/main.xml`) | The settings process writes; the daemon and `SharedSettings` in plasmashell reload on each save. |
| Hidden apps, the favourites' order and folders | `appgridrc` (`LaunchStateStore`) | `KConfigWatcher` |
| New-app baseline, learnt hints | `appgridstaterc` | `KConfigWatcher` |
| Which apps are favourites | KActivities links, shared with Kickoff (`FavoritesStore`) | KActivities' own signals |
| App usage | KActivities ([usage.md](usage.md)) | live queries; the scores on open |
| A widget's panel button, its popup size | Plasma's `plasma-org.kde.plasma.desktop-appletsrc` | Plasma |

Each edit is made on what is stored, not on a process's copy
(`FavoritesStore::setFreshen`), so two launchers editing at once do not
undo each other.

Two D-Bus surfaces connect them directly:

- `dev.xarbit.appgrid.Standalone` (`src/dbus/`, served by the daemon): a
  widget toggles or opens the daemon (`StandaloneClient`); the settings it
  starts as a process of their own (`appgrid --configure`, served as
  `dev.xarbit.appgrid.Settings` while it runs). A
  daemon that is not the installed build - left running across an upgrade -
  is asked to quit and replaced.
- `dev.xarbit.appgrid.Plasmoid` (served by a widget, `AppGridPlasmoidService`):
  the daemon asks a widget for what needs a corona - pin an app to the Task
  Manager, which screen the panel icon is on, the panel button's
  appearance (`PlasmoidClient`).

Whether a peer is on the bus is known without blocking: `BusPresence` asks
once, asynchronously, then follows a `QDBusServiceWatcher`.

## KDE underneath

| Need | KDE API |
|------|---------|
| Installed apps, the menu and its categories | `KService`, `KServiceGroup` (kmenuedit's layout), KSycoca |
| Launching | `KIO::ApplicationLauncherJob`, `KIO::CommandLauncherJob`, `KTerminalLauncherJob` |
| Favourites, app usage, activities | KActivities, KActivities Stats |
| Search beyond apps | KRunner (`KRunner::ResultsModel`), in process |
| Default apps | `KApplicationTrader`, `mimeapps.list` |
| Files: favourites | KIO, `KFileItem`, `KDirNotify` |
| "Manage in Discover" | AppStream |
| Settings | KConfig, KConfigXT |
| Session and power actions | LibKWorkspace (`SessionManagement`, behind `SessionControl`) |
| Pin to the Task Manager | Kicker's `ContainmentInterface` - the one private Plasma module, see `TaskManagerPinner.qml` |
| Window, theme | Plasma (`PlasmaWindow`, `PlasmaQuick::globalEngine()`), Kirigami, layer-shell-qt |

Which freedesktop specs that follows is in [freedesktop.md](freedesktop.md).

## The QML

`package/contents/ui/`, shared by the three front ends; each has a small
entry (`package/variants/center/main.qml`, `package/variants/panel/main.qml`,
`package/standalone/main.qml`) that hosts `GridPanel`.

| Directory | Holds |
|-----------|-------|
| `views/` | `GridPanel` and what it lays out: the grid, the category views, the menu folders, the search results |
| `widgets/` | The pieces: tiles, header, category bar, dialogs, menus |
| `controllers/` | Non-visual glue: config cache, launch routing, favourites, session actions |
| `config/` | The settings pages |
| `js/` | Pure helpers, unit-tested in `tests/qml/` |

Logic lives in C++ (models, stores, ranking); QML composes and binds. What
the views need comes through `plasmoidBridge` (the controller) and the
config.

The app list (`AppFilterModel`) is the base every view reads; the views
are its consumers, each reading it only while it shows - the flat grid
hidden behind the category sections or folders holds none. What the
launcher has (General - Optional Features: All applications, the favourites, the
Recently Used row, the search commands) follows one rule, `js/features.js`: the views read it
through `controllers/Features.qml`, the settings pages directly, so they
offer only what there is; the favourites themselves exist only
while switched on (`FavoritesFeature`). `ViewState` holds the selected
tab: without All, none picked is the first category.

## Tests

C++ tests are in `tests/`, one per unit, run offscreen and in the C locale;
those that need kactivitymanagerd or KRunner run on a private bus with a
throwaway home (`tests/run-with-activities.sh`). The QML suite is
`tests/qml/`. How to run them is in [CONTRIBUTING.md](../CONTRIBUTING.md).
