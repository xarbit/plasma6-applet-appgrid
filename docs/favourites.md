<!--
SPDX-FileCopyrightText: 2026 AppGrid Contributors
SPDX-License-Identifier: GPL-2.0-or-later
-->

# Favourites

> **Applies to AppGrid 2.0 and later** (Plasma 6.8+). AppGrid 1.9.x is built
> differently; see its `maintenance/1.9.x` branch.

Which favourites there are, how AppGrid arranges them, and how an edit
travels. Reflects the code in `src/favorites/favoritesstore.cpp`,
`src/favorites/appgridfavoritesmodel.cpp`, `src/favorites/favoritesgroupedmodel.cpp`,
`src/state/favoritesfolderlogic.cpp`, `src/apps/favoriteid.cpp`, `src/favorites/favoritekey.h`,
`src/state/launchstatestore.cpp`, `src/core/appgridcore.cpp`, `src/apps/documentinfo.cpp`
and `src/apps/webicons.cpp`.

## Two stores, each the truth of its part

| What | Where | Shared with |
|------|-------|-------------|
| **Which** favourites there are | KActivities links (`LinkedResources`) | Kickoff, Kicker - one list |
| **How** AppGrid arranges them: folders and order | `appgridrc` (`LaunchStateStore`) | every AppGrid front end |

A favourite added in Kickoff shows in AppGrid and the reverse; folders are
AppGrid's own. `FavoritesStore`, one per process in `FavoritesFeature`, joins
the two: every view reads it and every change goes through it - nothing keeps
a copy of the favourites (#243). Switched off (General - Optional Features), the
feature is not there at all: no query, no store, nothing in the views, the
menus or the search; on again, it reads both sources anew.

### KActivities

`AppGridFavoritesModel` reads the links with a KAStats query - the agents
`org.kde.plasma.favorites.applications` and `…documents`, the current and
the global activity - as Kicker's `KAStatsFavoritesModel` does, so no
migration is needed between the two. It writes them (`FavoritesBackend`:
link, unlink, pin to activities) under the agent Kicker would choose: an app
or a `.desktop` file as an application, any other file or URL as a document.

AppGrid owns this model instead of importing Kicker's private one so it can
keep a jump-list action as its own favourite (#64): Kicker stores
`applications:<id>?action=<a>` as the bare app.

The order KActivities keeps (per client, `dev.xarbit.appgrid.favorites`) is
mirrored from AppGrid's arrangement after each edit - once per burst, on the
next pass, by `FavoritesFeature::mirrorOrder`, its one writer (and, as it
goes, `FavoritesFeature`'s destructor, which flushes a mirror still pending). AppGrid
reads its own order from `appgridrc`, not from there.

A favourite whose app is uninstalled is filtered out, its link kept: it
returns with the app.

## One identity: FavoriteKey

The same favourite arrives in many spellings: `kate.desktop` and
`org.kde.kate.desktop`, `file:///home/u/a.txt` and `/home/u/a.txt`.
`FavoriteId::normalized` is the one rule that makes them one, and
`FavoriteKey` is its result as a type - only `FavoriteKeys` makes one, so
a string in another spelling cannot pass for a key:

| Kind | Key | Stored in KActivities as |
|------|-----|--------------------------|
| App | its menu id: `org.kde.kate.desktop` | `applications:org.kde.kate.desktop` |
| Jump-list action | verbatim: `org.kde.kate.desktop?action=new` | `applications:…?action=new` |
| Local file | its cleaned path, never resolved (no `stat()` on the GUI thread) | the path |
| Other URL | as it is: `https://kde.org/` | the URL |
| Default app | `preferred://browser` | as it is |

The path is a file's identity, in KActivities as in AppGrid: an id of
AppGrid's own would need a table back to the path, a second store of the
same fact.

## The arrangement

The interface calls a folder a **group** ("New Group", "Add to Favorites
Group", "Rename Group…"): favourites can be real folders too. The code, the
settings keys and the layout's tokens keep "folder".

`FavoritesFolderLogic::Layout` is a top-level order of tokens plus the
folder definitions:

```ini
[General]
favoriteLayout=app:org.kde.kate.desktop,folder:f-63dc4498aa2a,app:/home/u/a.txt

[FavoriteFolders][f-63dc4498aa2a]
Name=Games
Members=org.kde.kpat.desktop,org.kde.knights.desktop
```

- `app:<key>` - a favourite (any kind; the prefix is historical).
- `folder:<id>` - a folder; ids are `f-<hex>`, older ones `f<n>`.
- An app sits in one place only: the first folder holding it, else the top
  level.

The layout is the user's intent. KActivities decides which favourites
*are*; the views show the layout filtered to them. A list arriving in
batches after a start, or changed by Kickoff, never rewrites it - so it
neither loses a place nor needs repairing.

### Per activity

With *Each activity has its own* on (Favorites & Recent → Activities), each activity has its
own order and folders under `[Folders][<activity>]`; a folder can be made
global (in `[FavoriteFolders]`, shown in every activity). An activity
starts from the global order until its first edit saves its own.
`ActivityScope` reports the activity only once kactivitymanagerd answers:
a just-made `KActivities::Consumer` reports placeholder activities, and
acting on them would scope to the wrong one and prune its folders.

Which activities a favourite itself shows in is KActivities' - the menu's
*Show in Favorites* pins its link to them.

## The rules of an edit

The owner's decisions of 2026-12-18, each in one place (`FavoritesStore`):

- **Add:** a preview until KActivities lists the favourite - shown where it
  was dropped, not stored. Listed within 5 s, it is stored there; not, it
  goes without a trace. Listed later still, it is a favourite like any
  other, at the end of the top level.
- **Remove in AppGrid:** unlinked, its place gone at once; hidden until
  KActivities drops it (back, unplaced, if it never does).
- **Gone for another reason** (Kickoff, a deleted file): it keeps its place
  for when it comes back.
- **A hidden app** keeps its place and its link, and does not show.
  The favourites tab offers no *Hide Application* - a hidden favourite
  stayed one nobody saw; *Remove from Favorites* is the way out there.
  Everywhere else - the recents row, All, a category, a search - a
  favourite's *Hide Application* is greyed out until it is removed from
  them. Only an app is hidden, never a file or a link.
- **A folder** stays until the user dissolves it.

`FavoritesGroupedModel` is the favourites tab: the open folder, folders as
tiles or folded out, the order by name. A drag is a session on a copy of
what shows (`beginDrag`, `dragTo`, then `commitDrag` or `cancelDrag`); only
a commit reaches the store. A drag that never ends changes nothing.

The tab is the category bar's. With the bar switched off, the favourites
would be out of reach but for the start tab: the search field has a switch
for them at its end while nothing is typed (`GridPanel.favoritesSwitch`),
and Alt+Left/Right, Ctrl+Tab and a swipe page between them and All, where
their tab would stand. Back on All is the bar's All: the folders' root, the
sections' start. Where the launcher starts on the favourites, the switch is
the way to All instead: All's icon and name.

## Files and web links

A file favourite's existence and icon come from KIO, off the GUI thread
(`DocumentInfo`): a `stat()` in a model's `data()` blocked the launcher - and
plasmashell - on a dead network mount. What KIO reports changed (Dolphin
deleting, trashing, renaming, restoring) is looked up at once; the
launcher re-checks the file favourites on every open
(`recheckFiles`), for changes made without KIO. A deleted or trashed file
leaves the favourites with its link kept, and returns when restored.

A `.desktop` file's own name and icon are shown only when KDE trusts it
(`KDesktopFile::isAuthorizedDesktopFile`): an untrusted file could call
itself anything.

A web link's icon (`WebIcons`, off by default - *Load icons of web link
favorites from their websites*) is the site's `apple-touch-icon.png`, else the largest frame of its
`favicon.ico`, fetched through KIO, at most 256 KiB, decoded as PNG or ICO
only, kept a week. KIO's own favicon job scales to 16×16, too small for a
tile.

## Tests

- `tests/test_favoritesstore.cpp` - the rules of an edit.
- `tests/test_favoritesfolderlogic.cpp` - the layout's value transforms.
- `tests/test_favoriteid.cpp`, `tests/test_favoritekey.cpp` - one identity
  per favourite.
- `tests/test_favoritesgroupedmodel.cpp` - the tab, folders and drags.
- `tests/test_favoritesmodel.cpp` - against a real kactivitymanagerd.
- `tests/test_launchstatestore.cpp` - the arrangement on disk, per activity.
