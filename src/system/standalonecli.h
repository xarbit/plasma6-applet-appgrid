/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include <QLatin1String>

namespace AppGrid
{
/** The standalone daemon executable and the launch flags the plasmoid passes and
 *  the daemon parses. One source so the producer (AppGridPlugin) and the consumer
 *  (src/standalone/main.cpp) never drift. */
namespace Standalone
{
inline constexpr QLatin1String Executable{"appgrid"};
// The D-Bus/systemd activation entry point (see the installed .service units)
// starts the binary with this flag. It means "you are the resident daemon" — do
// not auto-show on start; wait for the activating method call (Toggle)
// that D-Bus queues and delivers once the service name is up.
inline constexpr QLatin1String FlagDaemon{"--daemon"};
// The autostart entry's: start the daemon only where the setting
// daemonAtLogin asks for it (LoginStart), else leave at once.
inline constexpr QLatin1String FlagAtLogin{"--at-login"};
// daemonAtLogin's "never": no daemon until the launcher is used.
inline constexpr int DaemonAtLoginNever = 2;
// The settings window, in a process of its own: no daemon, gone when closed.
inline constexpr QLatin1String FlagConfigure{"--configure"};
// Its name in a process list (at most 15 characters, the kernel's limit).
inline constexpr char SettingsProcessName[] = "appgrid-cfg";
inline constexpr QLatin1String FlagCompact{"--compact"};
// Replace a running (stale) daemon instead of forwarding to it — used by the
// plasmoid when the running daemon's version differs from the installed build.
inline constexpr QLatin1String FlagReplace{"--replace"};
// The widget (Panel or center) a start is for: the one that opened the
// settings window, whose panel button (icon/label) it then edits over D-Bus
// (#191), or the one whose toggle started the daemon. A running daemon gets
// the id as the ToggleFor() argument.
inline constexpr QLatin1String FlagPlasmoidId{"--plasmoid-id="};
}
}
