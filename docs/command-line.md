<!--
SPDX-FileCopyrightText: 2026 AppGrid Contributors
SPDX-License-Identifier: GPL-2.0-or-later
-->

# Command line and shortcuts

> **Applies to AppGrid 2.0 and later** (Plasma 6.8+). AppGrid 1.9.x is
> documented on its `maintenance/1.9.x` branch.

The centered launcher is a program of its own, `appgrid`. It runs once per
session: a second `appgrid` does not start another launcher, it tells the
running one what to do and exits - the way KRunner works.

## Commands

| Command | What it does |
|---|---|
| `appgrid` | Opens the launcher, or closes it when it is open. |
| `appgrid --compact` | Opens the launcher as just its search bar; the grid shows once you type. Closes it when it is open. |
| `appgrid --configure` | Opens the settings window, in a process of its own (`appgrid-cfg`). No launcher needs to run for it. |
| `appgrid --help` | Lists the options. |
| `appgrid --version` | Prints the version (`--author` and `--license` work too). |

The popup version on the panel (AppGrid Launcher Popup) is a Plasma
widget and has no command of its own; its settings open with
`appgrid --configure` too.

## Shortcuts

Set them in *System Settings → Keyboard → Shortcuts*, under AppGrid.

| Shortcut | Default | Runs |
|---|---|---|
| AppGrid | Ctrl+Meta+Space | `appgrid` |
| Open in Compact Mode | Meta+Ctrl+Alt+Shift+G, a placeholder: set your own key | `appgrid --compact` |

With an AppGrid Launcher widget in a panel, the **Meta** key opens the
launcher too: Plasma gives Meta to the launcher widget of a panel, as it
does for Kickoff. Without any widget, the shortcuts above open it.

To have the launcher always open as a search bar, without a shortcut of
its own, choose *Settings → General → How AppGrid opens → As a search bar,
until I type* instead.

## Options for AppGrid itself

These are used by AppGrid's widgets, its autostart entry and its D-Bus
activation. You don't need them by hand, and they may change.

| Option | Used by |
|---|---|
| `--daemon` | D-Bus activation: start in the background without showing the launcher. |
| `--at-login` | The autostart entry: start in the background only where the settings want it ready at login. |
| `--replace` | The widget, when the running launcher is from an older install: take over from it. |
| `--plasmoid-id <id>` | The widgets: which panel widget a launch or the settings are for. |

## See also

- [Troubleshooting](troubleshooting.md) - the launcher not opening, and
  more detail in the log.
