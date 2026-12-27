<!--
SPDX-FileCopyrightText: 2026 AppGrid Contributors
SPDX-License-Identifier: GPL-2.0-or-later
-->

# freedesktop / XDG compliance

> **Applies to AppGrid 2.0 and later** (Plasma 6.8+). AppGrid 1.9.x is
> documented on its `maintenance/1.9.x` branch.

What AppGrid reads, writes, and intentionally ignores from the
freedesktop / XDG specs. Reflects the code in `src/apps/appmodel.cpp`,
`src/menu/menuscanner.cpp`, `src/apps/appfiltermodel.cpp`,
`src/menu/menutree*.cpp`, `src/menu/menustore.cpp`, `src/menu/menuedits.cpp`,
`src/menu/menudocument.cpp`, `src/apps/defaultappsresolver.cpp`, `src/system/appstreamresolver.cpp`,
`src/system/discoverbackends.cpp`, `src/state/launchstatestore.cpp`, `src/usage/newappstracker.cpp`
and `src/plugin/appgridplugin.cpp`.

## Followed

| Spec | How |
|------|-----|
| [Desktop Entry Specification](https://specifications.freedesktop.org/desktop-entry-spec/latest/) | Reads `.desktop` files via `KSycoca` / `KService`. Honors `Name`, `Exec`, `Icon`, `Comment`, `GenericName`, `Keywords`, `Categories`, `Actions`, `OnlyShowIn` / `NotShowIn`, `NoDisplay`, `Hidden`, `TryExec`. One key of its own, `X-AppGrid-CopyOf=`, and only in the `.directory` copies it writes when the menu is edited (below); of the vendor ones it reads `X-SnapInstanceName`, to tell a Snap (the install source), and `X-AppStream-Component`, the app's AppStream id for "Manage in Discover". Translations are pulled from the matching `Name[lang]` / `Comment[lang]` entries. |
| `.desktop` **Actions** (jumplist) | Surfaced in the right-click context menu. Each action is launched via `KIO::ApplicationLauncherJob`. |
| [XDG Base Directory Specification](https://specifications.freedesktop.org/basedir-spec/latest/) | The launcher's settings, hidden apps, favourite folders and the favourites' order live in `$XDG_CONFIG_HOME/appgridrc`; what use leaves behind (the apps already seen for the new-app badge, whether the swipe back was learnt) in `$XDG_STATE_HOME/appgridstaterc` (`KSharedConfig::openStateConfig`). Both are shared by the daemon and both widgets, each following the other's saves; only each widget's panel button (icon, label) and the Panel widget's popup size are in Plasma's `plasma-org.kde.plasma.desktop-appletsrc`. Favourites themselves are KActivities links, shared with Kickoff; which apps were used, how much and last come from KActivities too ([usage.md](usage.md)). |
| [XDG Menu](https://specifications.freedesktop.org/menu-spec/latest/) | AppGrid walks `KServiceGroup::root()` to enumerate apps, the menu's `<Layout>` applied (the spec-standard way to discover them). The top-level menu groups are the categories. Settings → Appearance → *Grid*: *One grid* (a category tab filters it), *Sections by category* (a section per category, its first-level sub-menus under sub-headers - deeper ones fold into them; `CategoryLayout`) or *Groups by category* (the categories as folders, sub-menus at any depth: `MenuTreeSource` / `MenuTreeModel`, `MenuFolderView.qml`). Both category views follow the user's menu layout and order; the sort (A–Z, Most Used) is the flat grid's. With *Live-edit the application menu* on (General → Optional Features) AppGrid also writes the menu, as kmenuedit does: `$XDG_CONFIG_HOME/menus/applications-kmenuedit.menu` (`<Move>`, `<Layout>`, `<Include>` / `<Exclude>`, new `<Menu>`s), and a group's own copy of a shared `.directory` in `$XDG_DATA_HOME/desktop-directories/`, marked `X-AppGrid-CopyOf=` with the file it copies. Kickoff, Kicker and kmenuedit read the same files ([menu-editing.md](menu-editing.md)). |
| [AppStream](https://specifications.freedesktop.org/appstream-spec/latest/) | "Manage in Discover" opens `appstream://<component-id>`. The component id is the one the `.desktop` file declares (`X-AppStream-Component`), else resolved via `AppStreamResolver` (`src/system/appstreamresolver.cpp`), which loads one pool at a time off the GUI thread (`loadAsync`), shared by the lookups waiting on it, and frees it after. The matching Discover backend is picked by `DiscoverBackends` (`src/system/discoverbackends.cpp`) from the app's install source. |
| `mimeapps.list` defaults | The grid's *Default app* tier-promotion (browser, mail, etc.) reads every `mimeapps.list` of the XDG mime-apps spec, the desktop-specific `kde-mimeapps.list` first in each directory (`DefaultAppsResolver::loadMimeAppsDefaults`); per MIME type the most important file that names a default wins, as the spec says, then nudges those apps up within the same relevance tier. |

## Intentionally not surfaced

| Thing | Why |
|------|-----|
| Per-app `MimeType=` association management | Not a launcher's responsibility — left to `xdg-mime` / the system's mime-handler picker. AppGrid only *reads* defaults, never writes them. |
| Custom `.desktop` fields | None in app entries (it reads two vendor keys, above; its one key is in its own `.directory` copies). Anything AppGrid needs to know about an app is either in the standard fields or in AppGrid's own config — keeps `.desktop` files portable to every other launcher. |

## Layered on top

| Behavior | What it does | Why it's not a spec violation |
|------|------|------|
| **Hide Application** | Records the app's storage id in AppGrid's own `hiddenApps` config. Does **not** write `NoDisplay=true` to the `.desktop` file. | System-wide `NoDisplay` would also hide the app from Kickoff, KRunner, Activities — overriding the user's choice everywhere. AppGrid's hide is launcher-local on purpose. The .desktop file stays untouched. |
| **Launch broadcast** | Every launch of an app is reported to KActivities - not a document's or a web link's, which are no app - via `KActivities::ResourceInstance::notifyAccessed` with the URL `applications:<storage-id>` (`applications:<storage-id>?action=<name>` for a jump-list action) and the agent `dev.xarbit.appgrid`. | KActivities convention; the `applications:` scheme is the standard URI for desktop-file resources. AppGrid is a *contributing* launcher — Kickoff / KRunner count our launches in their own frecency views, and we read every launcher's use back for Recently Used, the Most Used sort and the search's usage tiebreak ([usage.md](usage.md), [search-pipeline.md](search-pipeline.md)). |
| **Category source — the KDE menu** | The top-level `KServiceGroup` groups are the category list — whatever the user has configured in `kmenuedit` (or their distro ships). A category is identified by its menu folder, not its translated caption; apps at the menu's root fall in *Other*. | The menu file decides which `Categories=` values land in which group, as for Kickoff; AppGrid keeps no mapping of its own. |

## Practical implications

- An app you hide in AppGrid still appears in Kickoff / KRunner. To hide it everywhere, set `NoDisplay=true` in its `.desktop` file (or use `kmenuedit`).
- Apps with `NoDisplay=true` do not show: the menu walk asks KServiceGroup to exclude them (`excludeNoDisplay`), and `MenuScanner::entryFor` skips them too, for the apps looked up by id rather than found in the menu (favourites outside it). `Hidden=true` entries are not in KSycoca at all.
- An app you pin to the panel Task Manager / drag to the Desktop goes through Plasma's `Kicker::ContainmentInterface::addLauncher` — same SPI Kickoff uses; the dropped item is a `.desktop` reference, not a copy.
- The category list is the top-level menu groups (kmenuedit's layout). Apps the menu lists at its root land in *Other*.

## What would break the spec (and we don't)

- Writing private keys into `.desktop` files.
- Persisting user state inside `.desktop` files instead of AppGrid's config.
- Treating `Categories=` as a single value (it's a semicolon-separated set).
- Ignoring `OnlyShowIn` / `NotShowIn` (other DE's apps would leak in).

None of these are done.
