<!--
SPDX-FileCopyrightText: 2026 AppGrid Contributors
SPDX-License-Identifier: GPL-2.0-or-later
-->

# Troubleshooting

> **Applies to AppGrid 2.0 and later** (Plasma 6.8+). AppGrid 1.9.x is
> documented on its `maintenance/1.9.x` branch.

What to look at when AppGrid does not behave, and how to tell AppGrid's
part from the desktop's. Everything here only reads, unless it says it
changes something.

## Recently Used or Most Used do not change

Both lists, and the search's tie-break by use, come from KActivities
(`kactivitymanagerd`), as Kickoff's do ([usage.md](usage.md)). AppGrid
reports each launch to it (`notifyAccessed`, agent `dev.xarbit.appgrid`)
and reads the scores back when the launcher opens. When the lists stand
still, first see whether KActivities records anything at all - for any
program, not only AppGrid:

```sh
sqlite3 "file:$HOME/.local/share/kactivitymanagerd/resources/database?mode=ro" \
  "SELECT initiatingAgent, targettedResource, datetime(start,'unixepoch','localtime')
   FROM ResourceEvent ORDER BY rowid DESC LIMIT 5;"
```

`mode=ro` opens the database read-only; it does not disturb the running
service. Launch an app, run it again: a new row should be on top. If the
newest rows are days old for every agent (AppGrid, the task manager,
Dolphin), KActivities stopped recording, and AppGrid shows what it last
had.

Look at the service:

```sh
qdbus6 org.kde.ActivityManager /ActivityManager/Activities CurrentActivity
qdbus6 org.kde.ActivityManager /ActivityManager/Activities ListActivities
tail ~/.local/share/kactivitymanagerd/resources/errors.log
```

- **`CurrentActivity` is empty, or names an activity `ListActivities`
  does not list.** KActivities files every use under the current
  activity; without a valid one it drops them. Switch to an activity
  (<kbd>Meta</kbd>+<kbd>Tab</kbd>), or set one - this changes the
  session:

  ```sh
  qdbus6 org.kde.ActivityManager /ActivityManager/Activities SetCurrentActivity <id from ListActivities>
  ```

  After restarting the service, Plasma does not set the activity again
  until the next login: set it the same way.
- **`errors.log` says "database is locked".** A second process wrote the
  database. Restart the service - this changes the session:
  `systemctl --user restart plasma-kactivitymanagerd`. Nothing recorded is
  lost; uses that were never recorded stay missing.

Then launch an app once more and check the newest row again.

## Favourites are not kept

Favourites are KActivities links, shared with Kickoff
([favourites.md](favourites.md)): the same service as above. Without a
running `kactivitymanagerd` AppGrid shows no favourites, and new ones are
not stored. Check it as above; `ListActivities` must answer.

## The launcher does not open, or shows an old version

The launcher is the `appgrid` daemon, started by D-Bus under systemd
(`appgrid.service`); the widget only toggles it
([architecture.md](architecture.md)).

```sh
systemctl --user status appgrid.service
journalctl --user -u appgrid.service --since today
coredumpctl list appgrid
```

After installing an update, a daemon still running the old build is asked
to quit and the new one starts: one restart at the update is expected,
not a crash. A restart without an update, or an entry in `coredumpctl`, is
worth a bug report with the journal lines around it.

## More detail in the log

AppGrid logs warnings only. For more, per category:

```sh
QT_LOGGING_RULES="dev.xarbit.appgrid*.debug=true" appgrid --daemon
```

Quit the running daemon first (`qdbus6 dev.xarbit.appgrid /Standalone Quit`).
The categories: `dev.xarbit.appgrid` (general), `dev.xarbit.appgrid.frecency`
(ranking by use), `dev.xarbit.appgrid.perf` (timings). `kdebugsettings`
lists and sets them too.

## Search finds an app too late, or not at all

The search reads the apps' own `.desktop` files: name, generic name,
keywords, description, the untranslated fields, its freedesktop
categories, and the words of apps of the same kind
([search-pipeline.md](search-pipeline.md)). A word that is in none of
them for any installed app cannot find it. To see what an app offers:

```sh
grep -E '^(Name|GenericName|Comment|Keywords|Categories)(\[[a-zA-Z_]+\])?=' \
  "$(grep -l '^Name=Thunderbird' /usr/share/applications/*.desktop /var/lib/flatpak/exports/share/applications/*.desktop 2>/dev/null | head -1)"
```

The order within equal matches follows the favourites, the default apps
and use - the last one only while KActivities records it (above).

## Reporting a bug

[Open an issue](https://github.com/xarbit/plasma6-applet-appgrid/issues)
with AppGrid's system info (Settings → About → *Copy*), what you did, what
you expected, and the journal lines from the time it happened.
