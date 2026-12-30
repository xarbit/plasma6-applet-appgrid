<!--
SPDX-FileCopyrightText: 2026 AppGrid Contributors
SPDX-License-Identifier: GPL-2.0-or-later
-->

# Arranging the system categories (design)

> **Applies to AppGrid 2.0 and later** (Plasma 6.8+). Built as it says,
> but for what [Later](#later) holds; kept up to date with the code.

With **Live-edit the application menu** on, the categories are
edited in AppGrid, in whichever way the apps are arranged - each
arrangement offers what it shows ([the table](#what-each-arrangement-offers)),
*Groups by category* all of it, as the favourites groups are: apps moved between
groups and reordered, groups created, renamed, given an icon and deleted,
groups moved into other groups, the category tabs renamed, given an icon
and reordered. The edits go into the KDE
application menu itself - the file the Menu Editor (kmenuedit) writes - so
Kickoff, Kicker, the Menu Editor and every AppGrid show the same menu.

It answers the rest of [#18](https://github.com/xarbit/plasma6-applet-appgrid/issues/18):
folders made by drag and drop, as GNOME's app grid has, went into the
favourites; the categories' own groups, nested as the Menu Editor nests
them, were left to kmenuedit until now.

And it answers [#241](https://github.com/xarbit/plasma6-applet-appgrid/issues/241),
split from [#223](https://github.com/xarbit/plasma6-applet-appgrid/issues/223):
reordering the icons by drag in the category views. #241 asked first
where a moved icon is stored and what a menu change does to it: in the
KDE menu itself, as the folder's `<Layout>` (the schema below), so the
Menu Editor, Kickoff and Kicker have the same order and a menu change is
read as any other.

Removing an app from the menu (for all launchers) comes in a second step;
see [Later](#later).

## The setting

Settings → General → *Optional Features*:

- **Live-edit the application menu** (`arrangeSystemCategories`, Bool, default
  off). Under it, always shown, what it does on and off: the edits are
  made in KDE's menu itself, so Kickoff, Kicker and the Menu Editor change
  too.
- With every arrangement: each offers the edits it can show (the next
  section).

Settings → General → System, at the end of the page:

- **Restore an earlier menu…**: the saved menus, by date (see
  [Saved states](#saved-states)) - the way back with editing on or off.

The setting is per launcher (it allows editing from that launcher); what
is edited is shared by all.

## What each arrangement offers

The same edits, the same menus and dialogs, wherever the arrangement
shows the thing they change. The category bar is the same in all three.

| | All apps in one grid | Sections by category | Groups by category |
|---|---|---|---|
| **Category tabs**: rename, icon, reorder (drag, *Move Left* / *Move Right*), *New Category*, delete, *Restore Default* | ✓ | ✓ | ✓ |
| **An app**: *Move to Category ▸* / *Add to Category ▸* a category or group, *Remove from This Category*, *Also in* (*Listed In* where its category is not one) | ✓ (from the category tab it is shown under) | ✓ (from its section or sub-section) | ✓ |
| Dropping an app on a tab: move there (Ctrl: add); a group tile too | ✓ an app, from its category under the tab (in several there: added) | ✓ an app, from its section's | ✓ |
| **Order of the apps** in a category or group, *Sort A–Z* | - (the flat grid has its own sort, A–Z or Most Used) | ✓ dragging, live, as the favourites; into another section or sub-section too (moved, Ctrl: added) | ✓ dragging, as the favourites |
| **Sub-groups**: create, rename, icon, delete, move into another group | Through *Move to ▸* only (the grid does not show them) | ✓ on the section and sub-section headers' context menu | ✓ on the group tiles, dragging |
| Creating a group by dropping an app on an app | - | - | ✓ as the favourites |

- In the flat grid, an app's category is the one it sits in under the
  selected tab (under *All apps*, in the whole menu) - the tab's category
  itself or one inside it, which the flat grid does not show; in the
  sections, the one under its section or sub-section (deeper ones fold
  into a sub-section). In several there, *Move from All 2 Categories to ▸*
  moves it out of all of them into the one chosen, said outright; *Add
  to Category ▸* adds it, and *Listed In ▸* opens where it is. A
  selection moves when all of it is in one.
  *Add to Category ▸* is off where it is already.
- Deleting the category whose tab is selected selects the first tab, as
  when a category disappears today.
- Inside a group, the header shows every level between the top one and
  it as a crumb, to go to with a click; the top level - the whole menu,
  or the category tab's group - is Back's and the tab's own. A drag held
  on a crumb goes to that level; dropped on one, with editing on, the app
  or group is moved there from where it came from.
- Inside a group, a drag held on the Back header goes up a level, a
  level a dwell, as a favourites folder's does (`DrillBar`) - with
  editing off too, as that edits nothing: up there the app goes to a
  tab, the desktop or a panel. With editing on it is moved from the group
  it came from, which the grid keeps from the drag's start
  (`FavoritesReorderArea._fromPath`): into a group held on, into a new
  group with an app held on, else into the group open (`moveApps`). A
  drop on the header itself takes nothing out of the group, and a file
  from another program is not taken there.
- In the sections an app is dragged along, live: the others make room
  where it would go, across rows and sections (`CategoryRowsModel`'s drag
  session; the rows change in place, never reset, so the list keeps its
  place and the dragged cell). The apps slide to their new places as the
  grids' tiles do (`TileMove`): the cells stay and their apps change, so
  a cell slides its new app in from where it was shown; rows pushed on
  slide too. The list scrolls at its ends
  (`EdgeAutoScroller`). Let go, the menu is edited from what is shown
  (`CategoryEditing.sectionDrop`): in its group, that order
  (`MenuTreeModel::placeApps`); into another, moved there - added with
  Ctrl, or where it is in several there - and put in its place. What the
  menu cannot take goes back. The sections fold groups below a category's
  first level into its sub-sections: an app of such a group is moved, not
  reordered where it is shown (its group's order is not shown). Dragging
  out, to the desktop or a panel, stays as it was; a multi-selection is
  not reordered.
- A tab takes an app dropped on it from where its menu's *Move to
  Category* would take it (`CategoryEditing.originOf`: the group open,
  the category under the flat grid's tab, a section's - the drag carries
  that one, `DragSource.sourceMenuScope`). One in several there is added
  instead - out of which? - and so is any with Ctrl; the pointer shows
  KDE's copy mark then. A drop has no "move out of all": under Wayland a
  drag target learns of Ctrl and Shift only as Plasma's copy and move
  actions, and Shift arrives as the default move. That is the app's
  menu's, said outright: *Move from All 2 Categories to ▸* (there, it is
  then in the one chosen alone; `MenuTreeModel::moveAppsUnder`). A
  category tile, while the grid shows the menu's groups. It does not open on hover meanwhile
  (open-on-hover, `CategoryHoverSelect`, #176): the tab is outlined as
  a target instead - not drawn selected - with a "+" where the app is
  added, and only where the drop would be taken.
  Why one is refused is not said: a tooltip under a drag is not shown
  reliably under Wayland.
- A tab is dragged along the bar: the mouse at once, a finger after a
  long press lifts it (a swipe still flicks the bar). The other tabs make
  room where it would go; it lands there, as KDE's root `<Layout>`.
  Dragged towards an end of the bar and held there, the bar scrolls on
  and carries it along. A
  lifted tab let go without a drag opens its menu - on the release, not
  at the hold: open, Plasma's menu (a window of its own) would take the
  touch and the drag with it. *Move Left* / *Move Right* in its menu do
  the same by the keyboard: Alt+Menu or Alt+Shift+F10 opens the current
  tab's menu below it - the tabs take no focus, Alt is their key. (`CategoryTabMover`, `CategoryEditing`.)
- A category no app is in yet - one just made - has its tab too: the
  tabs came from the apps' categories alone, so it had none, whatever
  *Hide empty categories* said. That setting hides it as before, except
  while the menu is arranged here
  (`AppModel::withEmptyCategories`). The sections show no empty one.
- The tabs follow an edit at once - order, name, icon, a deleted one
  gone - from the menu tree (`MenuTreeModel.categories`); the apps' model
  follows when KSycoca has read it (its own check, ~1.5 s, cannot be
  hurried with public API).

## One source of truth

- **Reading stays KDE's.** What AppGrid shows is what KDE reads from the
  menu files (`KServiceGroup`, KSycoca), as today: `MenuScanner` /
  `MenuTreeSource` walk it, `<Layout>` already applied. AppGrid keeps no
  copy of the menu: an edit shows at once in the shown tree, and the
  rebuilt KSycoca replaces it moments later (see *Shown at once* below);
  the views follow it as they follow an edit made in kmenuedit.
- **Writing goes into the user's menu file**,
  `$XDG_CONFIG_HOME/menus/applications-kmenuedit.menu`: the file
  `plasma-applications.menu` merges in (`<MergeFile>`), the one kmenuedit
  writes. One file, so AppGrid's and the Menu Editor's edits are one menu
  and either can change what the other did.
- **Names and icons** go where kmenuedit puts them: a copy of the group's
  `.directory` file under the same name in
  `$XDG_DATA_HOME/desktop-directories/`, which takes the place of the
  package's (XDG data directories: the user's first). A new group gets a
  `.directory` file of its own there. The packages' files in `/usr/share`
  are never changed.
- **App files are not touched** in this step: moving an app changes the
  menu file only, not its `.desktop` file.

## Public API only, and what it limits

AppGrid edits the menu through what KDE and freedesktop.org publish, and
nothing else - no Menu Editor code, no private KService headers, no
private D-Bus calls:

- **Reading:** `KServiceGroup`, `KService` and `KSycoca` (KService 6),
  as Kickoff reads the menu.
- **Writing:** the files themselves, as the
  [Desktop Menu Specification](https://specifications.freedesktop.org/menu-spec/latest/)
  and the [Desktop Entry Specification](https://specifications.freedesktop.org/desktop-entry-spec/latest/)
  define them: the user's menu file and `.directory` files, in the places
  the Menu Editor writes (the schema below). KDE has no public API that
  edits the menu; the Menu Editor writes these files too.
- **Rebuilding:** `KSycoca::ensureCacheValid()`, the public call that
  rebuilds the database when the files are newer, on a worker thread;
  `KSycoca::databaseChanged` for the other processes.

What that leaves out, and what AppGrid does instead:

- **No hurrying KSycoca** (KDE's menu database). `ensureCacheValid()`
  checks at most once per ~1.5 s, so a second edit within that is
  rebuilt after it - the store asks again after about 2 s; the tree
  shows an edit at once meanwhile (*Shown at once*).
- **No telling the other launchers directly.** They learn of a rebuilt
  menu from `databaseChanged`, which KService can miss sending ("can be
  lost", under [What KDE does](#what-kde-does-verified-step-1)): every
  AppGrid in the process reloads on its own store's word; Kickoff and
  the others see the change at their next read or start.
- **No lock with the Menu Editor.** It has no shared lock or reload
  signal: an open Menu Editor that saves writes over what AppGrid changed
  meanwhile ([Limits](#limits)).
- **No transactions, no undo, no record of who changed what.** The menu
  is a file anyone may write, so AppGrid saves whole copies of it and a
  restore puts the whole menu back ([Saved states](#saved-states)) -
  the Menu Editor's later edits included.
- **No removing an app from the menu for all launchers** in this step:
  that writes the app's `.desktop` file, a later step ([Later](#later)).

## The schema: what AppGrid writes

The menu file is a [freedesktop menu](https://specifications.freedesktop.org/menu-spec/latest/)
document. Its root `<Menu>` is merged into the system menu's root, and a
`<Menu>` with the same `<Name>` as a system menu (`Utilities`, `Games`)
extends that menu. AppGrid reads the whole file, changes only the elements
below, and writes the rest back as it found it - what kmenuedit wrote
(`<Deleted/>`, its `<Layout>`s, its own `<Directory>`s) included.

| Edit | In the menu file | Other files |
|---|---|---|
| Move app *a* from group *X* to *Y* | In *X*: `<Exclude><Filename>a</Filename></Exclude>`; in *Y*: `<Include><Filename>a</Filename></Include>`; each removes the opposite element for *a* in its menu; moved back, *a* is `<Include>`d in *X* and `<Exclude>`d in *Y* - the file cannot tell what their own rules take, so both stay, true and harmless | - |
| Copy app *a* into group *Y* (it stays where it is too) | In *Y*: `<Include><Filename>a</Filename></Include>`, any `<Exclude>` of *a* there removed, as kmenuedit's paste after *Copy* | - |
| Where a moved or copied app shows in *Y* | *Y* without a `<Layout>` of its own: by name, where KDE sorts it (in the user's language; a name the two collations order apart shows elsewhere until the rebuild). With one: after *Y*'s apps, *Y*'s `<Layout>` rewritten (as *Reorder*) to list it there, so it shows there at once and after KSycoca's rebuild alike | - |
| Remove app *a* from group *X* while it is in another group too | In *X*: `<Exclude><Filename>a</Filename></Exclude>`, any `<Include>` of *a* there removed. Offered only while *a* is in another group: removing an app from its last group is *Remove from the application menu* ([Later](#later)) | - |
| Sort a group A–Z | That menu's `<Layout>` removed: KDE's default layout then applies (`<Merge type="menus"/>`, `<Merge type="files"/>`: groups, then apps, each by name), in the user's language, and apps installed later fall into place. kmenuedit's *Sort All by Name* instead writes a fixed order, groups and apps mixed, in the language it ran in | - |
| Reorder inside a group (apps and sub-groups) | That menu's `<Layout>`: `<Merge type="menus"/>` before the first group, then `<Menuname>` / `<Filename>` in the new order, `<Merge type="files"/>` last - a group added later shows first among the groups, an app installed later after the listed apps. kmenuedit writes the files' `<Merge>` before the first app instead, which puts a new app first | - |
| Reorder the tabs | The root's `<Layout>` (`<Menuname>` per category), as kmenuedit writes it | - |
| Create a group in *X* | `<Menu><Name>…</Name><Directory>….directory</Directory></Menu>` in *X*, then the move of its first apps. `<Name>`: the name given, made unique among *X*'s groups, as kmenuedit does | A new `.directory` with `Name=`, `Icon=`; its file name from the name, made unique (`Tools.directory`, `Tools-2.directory`), as kmenuedit names them |
| Rename / set the icon of group or tab *X* | - (a shared file: *X*'s own `<Directory>`) | *X*'s `.directory` copied to the user's `desktop-directories` under the same name (if not there yet), `Name=` / `Icon=` set. A file other groups share too (a package's `kf5-more.directory` names six "More"): a copy of *X*'s own instead, `Graphics-More.directory`, marked `X-AppGrid-CopyOf=`, which *Restore Default* takes away again |
| Move group *G* into group *Y* (a tab too: it becomes a sub-group) | In the root `<Menu>`: `<Move><Old>`*G*'s path`</Old><New>`*Y*'s path/*name*`</New></Move>`, full paths; `<NotDeleted/>` in the new place, as kmenuedit. *name* is *G*'s, made unique among *Y*'s groups (the spec merges two menus of one name). A later move of the same group rewrites that `<New>` instead of adding a second `<Move>`; moved back, the `<Move>` goes. *G* leaves its old parent's `<Layout>` | - |
| Delete group or category *X* | `<Deleted/>` in *X*, as kmenuedit; nothing moved | - |
| Restore one category or group *X* to the system's | The user file's `<Menu>` for *X* removed (its `<Include>`s, `<Exclude>`s, `<Layout>`, `<Deleted/>`), with its sub-groups' - the groups made inside it go too | *X*'s `.directory` copy removed where a package has one of that name (its rename and icon undone) |

- This is what kmenuedit writes for the same edits (read from its source,
  `menufile.cpp`, `menuinfo.cpp`, `treeview.cpp`; no code taken over), so
  either tool can change what the other did.
- A rename drops the copied `Name[xx]=` translations and keeps one
  `Name=`, and a new icon its `Icon[xx]=`: a system category's file
  carries all of them (`Name[de]=Dienstprogramme`), and a translation
  left in place would show instead of the new name. The renamed category then has that name in every
  language; restoring a state from before the rename brings the
  translations back.
- A group's menu path (its `<Name>`s, "Games/Arcade/") changes only when
  the group is moved: a rename or an icon is only its `.directory` file.
  AppGrid keys one setting by that path, the category it opens on
  (`startCategory`). A move in AppGrid rewrites it in that launcher's
  settings; other launchers, and a move made in the Menu Editor or by a
  restore, leave it pointing nowhere, and that launcher opens on all
  apps, as today.
- Moves: kmenuedit writes `<Move>` in the menu the two paths share, with
  a note in its source that this "breaks stuff"; AppGrid writes it in the
  root with full paths, which the spec allows and kmenuedit reads. What
  the user's file adds to the moved menu (kmenuedit's `<Include>`s, its
  `<Layout>`) moves with it: the spec applies moves after merging. A group
  cannot be moved into itself or one of its sub-groups.
- **Move and copy.** *Move to ▸* takes an app out of the group it is
  shown in and puts it into another; *Add to Category ▸* puts it into another
  as well. Dragging moves; dragging with Ctrl held copies, as in Dolphin
  (on touch: the menu).
- **Also in.** An app can be in several groups: by its `Categories=` (a
  system category), or copied. Its context menu then names them, *Also
  in: Graphics, Office*, each opening that group, and offers *Remove from
  This Group*. Moving it out of one group leaves it in the others.
- **Several at once.** With apps selected (Shift and the arrows, or Ctrl
  and a click), *Move to ▸*, *Add to Category ▸* and *Remove from This Category*
  act on all of them; one edit, one saved state.
- **Restore one.** *Restore Default* in a category's or group's context
  menu undoes what the user's file says about it alone - kmenuedit can
  only restore everything. Apps moved out of it come back into it; where
  they went, they stay (that is the other group's own entry), so they are
  then in both, and its context menu says so. Apps moved into it (or
  into a group made in it) go back where they came from: their
  `<Exclude>`s elsewhere go too - an app also taken out of another group
  on purpose comes back there as well. Groups made inside it go
  (their apps come back to it); `<Move>`s stay - a group moved into it
  or out of it stays where it was moved. The confirmation names what
  goes. A group made in AppGrid or the Menu Editor has no default: it
  offers *Delete* only.
- **Paths after moves.** `MenuDocument` resolves the file's `<Move>`s, so
  an edit always finds the menu a group is shown as: an edit to a moved
  group is written at its new path (the spec merges a moved menu into
  one there), and *Restore Default* of a moved group removes its
  entries at the old path and the new one.
- **Also in** comes from the menu walk AppGrid already does: it lists
  every place of an app (`occurrences`).
- An app excluded from every group leaves the menu (verified: it does not
  fall into *Other*). So *Remove from This Category* is offered only while
  the app is in another group.
- Deleting: any group, a system category too, with `<Deleted/>` alone,
  as kmenuedit. The apps in it leave the menu with it (those also in
  another category stay there); they are not moved anywhere, which would
  only pile them up in *Other*. A confirmation says so: "Delete *Games*?
  Its 30 apps leave the menu, unless they are in another category too.
  They stay installed. You can bring it back with Restore an earlier
  menu." Undoing is restoring a saved state.

## Classes

Pure first, the file last, as the favourites (`favoritesfolderlogic` is
pure, the store writes):

- **`MenuDocument`** (`src/menu/menudocument.{h,cpp}`, built): the menu file
  in memory (`QDomDocument`, Qt6::Xml). Parse, serialise, every `<Menu>`
  of a menu path ("Utilities/", "Games/Arcade/" - a file may hold one
  more than once), find or make one, every `<Move>` with full paths. A
  copy is a document of its own. No file I/O.
- **`MenuEdits`** (`src/menu/menuedits.{h,cpp}`, built): the edits above as
  pure functions, a document in and the edited one out: `copyApp`,
  `removeApp`, `moveApp`, `reorder`, `sortByName`, `freeName`,
  `createGroup`, `moveGroup`, `setDirectory`, `deleteGroup`,
  `restoreDefault`. What they cannot know - the names KDE shows in a
  group, the `.directory` file names - the caller passes in. None reads
  KSycoca or a file.
- **`MenuStore`** (`src/menu/menustore.{h,cpp}`, `QObject`, in `appgrid_core`;
  built): `edit()` reads the file fresh (none or
  empty: a new one; not a menu document: refused, never written over),
  applies a change and writes it atomically (`QSaveFile`); `setGroupLook()`
  writes a group's `.directory` (the package's copied, Name= / Icon= set,
  a rename dropping the Name[xx]=, a new icon the Icon[xx]=; a group without one gets a file of its
  own), the menu file after it, and checks first that it can. Then
  KSycoca rebuilds **off the UI thread**: a rebuild runs in the thread that
  asks for it (KSycoca is per thread in KF6), ~95 ms for 331 apps on a fast
  machine - a stutter right as an app is dropped. It is asked for on a
  thread of its own (one, so a round waits out the ~1.5 s interval of the
  one before; edits meanwhile make one more round), and the UI thread then
  only opens the new database. After the interval every store says
  `rebuilt()`, and the app model reads the menu again unless it already
  read that database (`AppModel::reloadIfStale`, the file's time).
  `tests/test_menurebuild.cpp`: 3000 apps, ~80 ms rebuilt on the UI
  thread, the UI thread's longest stop through `MenuStore` ~12 ms. The
  application ending meanwhile (the daemon or plasmashell quitting right
  after an edit) waits for a running rebuild while it goes down and drops
  one still waiting: left to `exit()`, a rebuild read files with KConfig's
  state gone and crashed (`tests/test_menurebuildexit.cpp`).
  kmenuedit's `KBuildSycocaProgressDialog` is a widgets dialog, not for a
  QML launcher. The saved states and restoring them
  ([Saved states](#saved-states)): `saveFirstState()`, a state before each
  edit, `savedStates()`, `restoreState()`. The only class that touches the
  files.
- **One edit API for all three arrangements**: the calls go to
  `MenuStore` by menu path and app id, so the flat grid, the sections
  (`CategoryRowsModel`) and the groups call the same ones; each view only
  decides what it offers. `MenuTreeModel` gets the same edit calls
  `FavoritesGroupedModel` offers QML (move into a group, out of it, reorder, create, rename, icon,
  delete), `editable` bound to the setting. The grid, its gestures and the
  group dialogs are the favourites' - no second drag-and-drop.
- **Shown at once, KDE's word last.** KSycoca rebuilds in the background
  (a second or so), and today a rebuild resets the app model
  (`AppModel::reload`), and with it everything the three arrangements
  are built from: the flat list, the sections (`CategoryRowsModel`), the
  menu tree. So an edit is applied right away to what they are all built
  from - the scan (`MenuScanner::RawScan`: folders and app placements),
  by pure functions - the rebuilt KSycoca replaces it when it comes, and
  the rebuild keeps the selected tab, the open group, the scroll position
  and the keyboard selection. Where the two differ, KSycoca's is shown.
- **Every edit without dragging** (KDE's HIG, the keyboard): an app's
  context menu has *Move to ▸* (the groups of its level, *New Group*), a
  group's *Move to ▸* (the groups it may go into), a tab's *Move Left* /
  *Move Right*, as the favourites' menus do.
- **The category bar's tabs** get *Edit Category…* (its name and icon in one dialog) in their
  context menu (and long press), through the same `MenuStore` calls. With
  the bar hidden, the same edits are on the categories' section headers
  (sections) and group tiles (groups); the flat grid without the bar has
  no category to edit, and offers *Move to Category ▸* / *Add to Category ▸* only.

## Wording

One word for each thing, the same verbs for both (UX review
2026-12-19):

- The favourites have **groups**; the application menu has
  **categories** (as the tabs and Kickoff call them; one inside another
  is a category too). An app's menu never says "group" for the menu's.
- The same verbs: *New Group* / *New Category…* (the dialog asks a
  name and an icon; the favourites' is made at once, so no ellipsis),
  *Add to Favorites Group ▸* / *Add to Category ▸* (in it as well),
  *Move to Category ▸* (out of this one), *Remove from Group* /
  *Remove from This Category*, *Edit Category…*, *Delete Category…*.
- While the menu is edited here, an app's menu shows the favourites'
  entries and the menu's apart, each under its heading (*Favorites*,
  *Application Menu*).
- The categories to move or add to nest as the menu: a category with
  others inside is a submenu, itself first in it; Lost & Found is not
  offered (it takes no app).

## Writing safely

- **Read, change, write, every time.** No edit works on an older copy, so
  an edit made in kmenuedit in between is kept.
- **Atomic.** `QSaveFile`: the file is the old one or the new one, never
  half.
- **Unknown stays.** Elements AppGrid does not edit are written back
  unchanged; a file that does not parse is not written over (the edit
  fails, the views stay as they were, a warning is logged).
- **Saved menus, written whole** ([Saved states](#saved-states)): a
  crash or a second AppGrid never leaves half of one.

### Saved states

> **In short.** AppGrid saves a copy of your menu before it first
> changes it, and again before each round of editing - a round ends when
> you close the launcher, or after two minutes without an edit. The last
> 20 are kept, plus the one from before AppGrid ever changed the menu,
> which is never deleted. To go back: Settings → General → *Restore an
> earlier menu…*, pick a date, confirm. Going back undoes every change
> made after that date - the Menu Editor's too. Your menu as it is now is
> saved first, so a restore can be undone the same way.

Why whole copies: AppGrid and the Menu Editor edit the same files, so a
backup of "what AppGrid wrote" cannot be told apart from what the Menu
Editor wrote after it; restoring it would silently undo the Menu
Editor's work. A **saved menu** (a *state* in the code and in the
journal's warnings) is the menu file - or that there was none - and the
user's `desktop-directories` folder as they were at one moment.

#### Editing, and a round of editing

- **Editing is on** while *Live-edit the application menu* is
  on ([the setting](#the-setting)). There is no edit mode to enter or
  leave and nothing to save at the end: each gesture of
  [the table](#what-each-arrangement-offers) writes the menu at once.
  With the setting off AppGrid makes no edits; *Restore an earlier
  menu…* still works, and writes the menu.
- **A round of editing** (a *sitting* in the code) begins with the first
  edit after the last round ended. It ends when the launcher closes, or
  when two minutes have passed since the last edit
  (`MenuStore::kEditPhaseIdleMs`) - checked at the next edit, which
  matters for a launcher that stays open, such as a pinned one. All the
  edits of one round are undone by one saved menu.
- **One round for the whole computer:** every AppGrid - the panel
  widgets, the standalone launcher - edits the same menu, so they share
  the round. Its last edit's time is the date of a file, `edit-phase`, in
  the saved menus' folder; closing a launcher removes it.
- **A restore is an edit** too: the menu before it is saved first,
  whatever the round, so a restore is undone the same way.

#### The saved menus

- **The first one** (`first-<date-time>`) is the menu before AppGrid's
  first edit ever. It is saved once, never replaced, never deleted, not
  counted among the others, and always listed: the way back to the menu
  as it was before AppGrid. Switching the setting on saves none - the
  settings window may still revert it.
- **One before each round:** the menu as it was before the round's
  first edit. The last 20 are kept, the oldest going first.
- **No two alike:** when one is saved, an older one with the same menu
  file and `.directory` files goes, and is not counted - restores back
  and forth would else fill the 20 with copies. Never the first one.
- **No edit without a way back:** an edit whose saved menu cannot be
  written is not made. A saved menu is written whole into a temporary
  folder and renamed into place, named by its UTC time ("first-" before
  the first one's); only such a name is restored.

#### Restore an earlier menu…

At the end of the General page, with the setting on or off.

- **The list:** the saved menus, newest first, by date and time only;
  the first one marked "before AppGrid's first change".
- **Left out:** a saved menu that is exactly the menu as it is now -
  restoring it would change nothing. It is not deleted: if you edit on in
  the same round, it is that round's way back, and it shows again. The
  first one is listed always. (A menu that only *looks* the same need
  not be exactly the same: moving an app back leaves both moves written
  in the file, so the saved menu from before stays listed; restoring it
  is harmless.)
- **Restore:** the chosen saved menu is put back - every change after
  it undone, in every launcher. The menu as it is now is saved first.
  The dialog says so and is the confirmation itself. Choosing the one
  that is the menu now (the first one, listed always) does nothing.
- **What it writes:** the menu file as it was (or removes it), and the
  saved `.directory` files as they were. A `.directory` file made since
  is removed only if a package has one of the same name (it is a rename)
  or no menu file names it any more (the user's, those in
  `applications-merged`, the system's); others - Wine's own, say - stay.

#### Examples

- **Arranging for a while:** you open the launcher, move twenty apps,
  rename a category, close it. One saved menu, from before the first
  move; restoring it undoes all of it.
- **Two rounds:** the first day you move twenty apps; the next day you
  make a group. Two saved menus: the newer one (from before the group)
  undoes the group only, the older one (from before the first move)
  undoes both days.
- **Back to before AppGrid:** restore the first one. The menu before the
  restore is saved, so you can have it back the same way; the first one
  stays listed, though it is now your menu.

#### Good to know

- **Going back undoes everything after that date**, not only AppGrid's
  edits: a change made in the Menu Editor, or by a package that wrote
  your menu, goes too. AppGrid cannot tell them apart (see above).
- **Only the last 20 rounds** can be undone one by one; older ones go.
  The first one is kept for good.
- **A round can end sooner than you expect:** when the launcher closes
  for another reason, when another AppGrid launcher closes (they share
  one round), or after two minutes without an edit. The only cost is one
  saved menu more, never one too few.
- **The list can show 19 of 20:** a saved menu left out because it is
  your menu now still counts.
- **A clock set back** ends the round: one saved menu more, never an
  edit without one.
- **Other launchers may show an edit later:** see
  [Public API only](#public-api-only-and-what-it-limits).

#### Design notes

- **Two launchers saving at the same millisecond** (a rare race on the
  temporary folder): one or both of those edits are refused - nothing
  written, nothing lost; doing the edit again works.
- **"The menu as it is now" compares the files**, byte for byte
  (`MenuStore::fingerprintOf`): the menu file and every `.directory`
  file. A restore leaves a `.directory` file made since that a menu still
  names (Wine's, say), so the saved menu then differs by that file and is
  listed, though the menu looks the same; restoring it again changes
  nothing and saves one more.
- **Not touched:** `$XDG_DATA_HOME/applications` (the apps' `.desktop`
  files). The Menu Editor's *Restore to System Menu* empties it and
  `desktop-directories` whole; AppGrid never does.

### Limits

- **The Menu Editor open at the same time** keeps its own copy: saving
  there writes over what AppGrid changed meanwhile (as two kmenuedit
  windows would). Not detected.
- **The UI thread may still rebuild** if something reads KSycoca between
  a write and the rebuild's end (a launch looking an app up, say) and its
  own check finds the files newer than the database - KDE's own behaviour
  for any change on disk, at most once per its interval. Two rebuilds in
  one process are then serialized by KService itself (read in KService
  6's `kbuildsycoca.cpp`): `KBuildSycoca::recreate()`
  takes a `QLockFile` on the database's `.lock` - created exclusively, so
  a second thread waits as a second process would - before it touches its
  file-static state, and the database is written whole (`QSaveFile`). Not
  under the lock: two lazily filled static lists of resource folders,
  filled at the launcher's start on the UI thread, before any edit.
- **Two AppGrids editing at the same moment** (the daemon and a panel
  popup): each write is read-change-write in one go, so they only clash
  within milliseconds; the later write wins.

## Troubleshooting

The paths below are the defaults: with `XDG_CONFIG_HOME` or
`XDG_DATA_HOME` set, use those folders instead of `~/.config` and
`~/.local/share`. The journal's warnings say "state" for a saved menu.

| What | Where |
|---|---|
| Your menu file (AppGrid's and the Menu Editor's edits) | `~/.config/menus/applications-kmenuedit.menu` |
| Group names and icons | `~/.local/share/desktop-directories/*.directory` |
| Saved menus, and the round's `edit-phase` file | `~/.local/share/dev.xarbit.appgrid/menu-states/` |
| AppGrid's warnings (`menu editing: …`) | the journal, category `dev.xarbit.appgrid` |

These only read, unless said otherwise:

```sh
# The menu as KDE builds it, changing nothing: one line per app, its
# menu path and its id. Where one app is:
kbuildsycoca6 --menutest
kbuildsycoca6 --menutest | grep org.kde.kate.desktop

# Is your menu file well-formed? (no output: yes)
xmllint --noout ~/.config/menus/applications-kmenuedit.menu

# AppGrid's warnings since boot: a file it could not read or write, a
# saved menu it could not save.
journalctl --user -b | grep "menu editing"

# The saved menus: first-… is the one from before AppGrid.
ls ~/.local/share/dev.xarbit.appgrid/menu-states/

# A saved menu's menu file against yours. Group names and icons are in
# <saved>/desktop-directories/ and not compared; one saved when there was
# no menu file holds "no-menu-file" instead.
diff -u ~/.local/share/dev.xarbit.appgrid/menu-states/<saved>/applications-kmenuedit.menu \
        ~/.config/menus/applications-kmenuedit.menu

# Writes: rebuild KDE's menu database now (what every launcher reads);
# --noincremental re-reads everything, if it seems stuck.
kbuildsycoca6
kbuildsycoca6 --noincremental
```

**An edit shows in AppGrid, not in Kickoff.** Kickoff missed KDE's
notice ([Public API only](#public-api-only-and-what-it-limits)).
1. Run `kbuildsycoca6`, then reopen Kickoff.
2. Still old: restart the desktop shell -
   `systemctl --user restart plasma-plasmashell.service` (your panels and
   desktop close and come back).

**An edit shows nowhere, or is refused.** The menu file could not be
written, or it is not a menu file (AppGrid then leaves it as it is), or
the saved menu before it could not be saved (disk full, folder not
writable) - AppGrid makes no edit without one.
1. `journalctl --user -b | grep "menu editing"` says which.
2. `xmllint --noout` on the menu file.

**Edits came undone after using the Menu Editor.** It was open and saved
its older copy ([Limits](#limits)). Close the Menu Editor while arranging
in AppGrid, and restore the saved menu from before.

**A restore did more, or less, than expected.** A restore puts back the
whole menu of that date, everything after it undone. Compare with
`diff -u` (above) before restoring; to undo a restore, restore the saved
menu from just before it.

**A restore does nothing, the dialog stays open.** The saved menu is
incomplete, or the menu as it is now could not be saved first. See the
journal.

**No new saved menu after many edits.** One round: the launcher was not
closed, and no two minutes passed between edits. By design; closing the
launcher ends the round.

**A saved menu is missing from the list, or the list is empty.** It is
exactly your menu as it is now ("No earlier menu that differs from the
menu as it is now"): left out, not deleted. `ls` the folder: it is there.

**A renamed group, or its icon, is back as it was.** Its copy in
`desktop-directories` went - a restore, or the Menu Editor's *Restore to
System Menu*. Rename it again.

**The menu looks wrong everywhere, and no saved menu helps.**
**Last resort - this drops all your menu arrangements, AppGrid's and the
Menu Editor's.** First try restoring *before AppGrid's first change*. If
that does not help:
1. `mv -n ~/.config/menus/applications-kmenuedit.menu ~/applications-kmenuedit.menu.bak`
   (`-n`: an older `.bak` is not overwritten).
2. `kbuildsycoca6`: KDE shows its own menu again.
3. To undo: `mv ~/applications-kmenuedit.menu.bak ~/.config/menus/applications-kmenuedit.menu`,
   then `kbuildsycoca6`.

Renamed groups stay as they are (their copies in `desktop-directories`).

## What KDE does (verified, step 1)

Pinned by `tests/test_menuspec.cpp`: a system menu shaped as
`plasma-applications.menu`, a user file merged into it, read back through
`MenuScanner::scan`, in a German session.

- **The writes are read back** by `KSycoca::ensureCacheValid()` in the
  same process, with `databaseChanged` coming from the event loop after
  it. Two conditions:
  - KSycoca notices a change by its **folder's** time: a file rewritten
    in place is not seen. Every file is written new and renamed into
    place (`QSaveFile`).
  - It looks at most every ~1.5 s: a second write right after a first is
    seen only by a check after that. `MenuStore` checks again once the
    interval has passed; the edit shows at once anyway (*Shown at once*).
- **`databaseChanged` can be lost** (KService 6, `slotDatabaseChanged`).
  It comes from KDirWatch ~500 ms after the new database file. A read of
  KSycoca in that time opens the file quietly, and the signal then finds
  nothing new and is not sent. So a restore, with no shown-at-once view
  to cover it, stayed unseen until AppGrid was started again.
  `MenuStore::rebuilt()`, sent to every store of the process (each
  launcher's; the panel's applets share plasmashell), stands in for it
  for the app model, and through it the menu tree and the sections. The
  other listeners in the process (favourites, default apps, names and
  icons) do not follow a menu file. Other processes - Kickoff,
  kmenuedit's - depend on their next start or the next change
  (`aRestoreReachesTheAppsThoughKSycocaSaysNothing`). A change from
  outside - an app installed or removed, `kbuildsycoca6` run by hand -
  has no store to stand in: each open of the launcher reads the apps
  again if the database changed since (`AppGridController::refreshApps`,
  one look at the file's date).
- **A `.directory` file alone is not seen**: KSycoca does not watch
  `desktop-directories`. `MenuStore` writes the `.directory` files first
  and the menu file last, always, as kmenuedit's save writes both.
- **Renames:** the user's copy takes the package's place. kmenuedit's way
  (the translations kept, `Name=` set) shows the old German name in a
  German session; with the translations dropped the new name shows, and
  the icon.
- **An app excluded from its last group leaves the menu**: it does not
  fall into the unallocated menu (*Other*) - it was allocated, then
  excluded.
- **A deleted category takes its apps** (and its sub-menus) out of the
  menu; they do not fall into *Other* either.
- **The menu of the unallocated apps takes none moved in.** Plasma's
  *Lost & Found* (`<OnlyUnallocated/>`) keeps only apps no other menu
  took: an app moved into it is excluded where it was and still counted
  as allocated there, so it leaves the menu; one copied in does not come.
  `MenuStore::unallocatedMenus()` reads these menus from the system's
  menu file (as KDE finds it, `XDG_MENU_PREFIX`) and the user's (its
  `<NotOnlyUnallocated/>`, its `<Move>`s), and no app is moved, copied or
  dropped into one (`acceptsApps`). Out of it, and a group into it, work.
- **`<Move>` in the root with full paths** moves a system category with
  its sub-menus, its caption and what the user's file adds to it.
- **Order:** without a `<Layout>` of its own a menu shows its groups,
  then its apps, each by name; with one, the listed ones in its order,
  the unlisted at the `<Merge>`s, each kind by name.
- **Kiosk:** neither kmenuedit nor Kickoff / Kicker checks a restriction
  for editing the menu; there is none to follow.

Still open, for the hand test (step 5): kmenuedit opening a file AppGrid
wrote and keeping AppGrid's elements when it saves; a group kmenuedit
moved and AppGrid then moves on (two `<Move>`s: kmenuedit's inside a
menu, AppGrid's in the root); whether KRunner and
AppGrid's search still find the apps of a deleted category.

## Tests

In an isolated home (`XDG_CONFIG_HOME` / `XDG_DATA_HOME` in a temporary
directory), never the owner's menu:

- `MenuDocument`: round trip of real kmenuedit files (nested `<Deleted/>`,
  `<Layout>` with `<Merge>`, comments, the DTD line): unedited, the same
  elements in the same order; a file kmenuedit wrote (it serialises with
  `QDomDocument` too) comes back unchanged.
- `MenuEdits`: each edit alone and in sequence; copy leaves the app in
  its group; remove is offered only for an app in another group too;
  sorting removes only that menu's `<Layout>`; restoring one category
  leaves the others' entries and the `<Move>`s, and finds a moved group
  at both paths; an edit to a moved group lands at its new path; a group moved back
  leaves no `<Move>`, an app moved back is where it started; a group
  moved twice has one `<Move>`, what was written about it going along;
  restoring sends the apps it took in back; a name taken in the target is made unique; no move into its
  own sub-groups; delete writes only `<Deleted/>`.
- `MenuStore`: atomic write, a broken file is not overwritten; states
  saved before the first edit and before each round of editing (20 kept); restore
  with and without an earlier menu file, saving the current state first;
  a Menu Editor edit after a state is undone only by restoring that
  state; foreign `.directory` files stay.
- End to end: after each edit, KSycoca (with `plasma-applications.menu`
  from the test data) reads the menu the edit meant - the app in the new
  group, the order, the name.
- `startCategory` follows a group moved in that launcher.
- `MenuTreeModel`: an edit shows at once; a rebuild keeps the open group
  and the selection; a rebuild that disagrees wins.
- QML: the gestures and the *Move to Category* / *Add to Category* menus call the store
  only with the setting on; Ctrl copies; a selection moves as one edit;
  *Also in* names the other groups; each arrangement offers what the
  table above says, and no more.

## Steps

1. `MenuDocument`, `MenuEdits`, `MenuStore` with their tests.
2. The edit API on the models, the setting; in *Groups by category* the
   gestures in the groups (moving groups into groups included).
3. The category bar in all three arrangements: tab rename, icon, order
   (dragging), *New Category*, delete, *Restore Default*, dropping apps
   on tabs. The apps' *Move to Category ▸* / *Add to Category ▸* / *Remove from This
   Group* / *Also in* in all three; several at once; *Sort A–Z*; *New
   Group*; saved states and restore.
4. The sections view: its sub-section headers' menu, *Move Earlier* /
   *Move Later*.
5. Hand test against kmenuedit and Kickoff.
6. Dragging inside the sections view. Later: sorting out *Other*.

## Later

- **Remove from the application menu**: an app hidden in every launcher,
  as kmenuedit's *Hidden entry* - a copy of its `.desktop` file in
  `$XDG_DATA_HOME/applications/` with `NoDisplay=true`. Named apart from
  *Hide in AppGrid*, which only AppGrid follows. Not now (owner,
  2026-12-20). When it comes: the saved states do not hold those copies,
  so it needs its own way back (a list on the General page, *Restore* per
  app; a copy the user had already loses only `NoDisplay`).
- Undo of the last edit (the newest saved state, restored).
- **Sorting out *Other*** (step 6). Apps land in *Other* because no
  category's rules take them, so the rules cannot suggest a place. A
  suggestion would come from the app's freedesktop main category
  (`Graphics`, `Office`, `Game` …) and the top-level group whose system
  rules include that category: *Move to Graphics?* in the app's context
  menu. Apps without a main category get no suggestion. To be designed
  before it is built: where the rules are read (KServiceGroup does not
  give them), and what shows when the user has moved that category.
  Parked (owner, 2026-12-20): on his system *Other* holds only web apps,
  or is gone - nothing to try it on. Proposed for then: *Move to
  Graphics* in the app's menu, and *Sort Out Other…* on the category (a
  list with each suggestion ticked, applied in one edit); the rules read
  from the system's menu file with `MenuDocument`.

## Decided

- Any group can be deleted, the system categories too, as in kmenuedit;
  the apps are not moved first.
- Groups can be moved into other groups, the tabs too, as in kmenuedit
  (`<Move>`; nested groups were asked for in #18); AppGrid carries its
  `startCategory` along.
- Editing in every arrangement, each offering what it shows; not only in
  *Groups by category*.
- Beyond kmenuedit: restoring one category, moving and copying several
  apps at once, *Also in* with *Remove from This Category*, sorting a group
  A–Z; later, suggestions for the apps in *Other*. Not a marker on
  changed groups.
- The tabs are reordered by dragging them in the category bar (step 3).
- A new group: *New Category…* in the context menu - a tab's (one more
  on the bar), an empty spot of the grid (where the grid stands; the
  flat grid's: on the top level), *New Category Inside…* on a section
  header or a category tile - besides dropping an app on an app as in
  the favourites.
