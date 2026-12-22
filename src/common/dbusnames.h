/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include <QString>

/* The D-Bus names AppGrid serves and calls: the daemon's, each widget's and
   KWin's (review 2026-12-15, A13-SO). */
namespace AppGrid
{
/** Where the standalone `appgrid` daemon serves dev.xarbit.appgrid.Standalone
 *  (src/dbus): the daemon registers it, the plasmoid toggles the daemon
 *  through it. */
namespace Dbus
{
inline constexpr QLatin1String Service{APPGRID_APP_ID};
inline constexpr QLatin1String Path{"/Standalone"};
// Timeout for the few blocking session-bus calls (the version probe; the
// launcher-open screen lookups use the shorter OpenPathTimeoutMs). The default
// is 25s — far too long for a call made from plasmashell, where an
// unresponsive peer would otherwise freeze the panel. These peers answer in
// single-digit milliseconds; on timeout each caller has a safe fallback.
inline constexpr int CallTimeoutMs = 1000;
// Timeout for the screen lookups on the launcher-open path (KWin's active
// output, the plasmoid's panel screen). They block the window from showing,
// so cap the wait well below CallTimeoutMs: both answer in under a
// millisecond normally (about 15 ms at worst measured with plasmashell
// busy), and a miss falls back to the cursor's / primary screen.
inline constexpr int OpenPathTimeoutMs = 250;
// Methods of dev.xarbit.appgrid.Standalone the plasmoid calls by name, so a
// cold start and a running daemon share one code path.
// Always with the plasmoid id: the *For variants.
inline constexpr QLatin1String MethodToggle{"ToggleFor"};
inline constexpr QLatin1String MethodConfigure{"ConfigureFor"};
inline constexpr QLatin1String MethodToggleCompact{"ToggleCompactFor"};
}

/** The settings window's process (appgrid --configure): one at a time, a
 *  second launch hands it the widget it is for and leaves. */
namespace SettingsDbus
{
inline constexpr QLatin1String Service{APPGRID_APP_ID ".settings"};
inline constexpr QLatin1String Path{"/Settings"};
inline constexpr QLatin1String Interface{"dev.xarbit.appgrid.Settings"}; // as SettingsProcess declares it
inline constexpr QLatin1String MethodShow{"Show"};
}

/** KWin's session D-Bus surface. Queried for the active output to place the
 *  launcher on the right screen (the same source KRunner uses). */
namespace KWinDbus
{
inline constexpr QLatin1String Service{"org.kde.KWin"};
inline constexpr QLatin1String Path{"/KWin"};
inline constexpr QLatin1String Interface{"org.kde.KWin"};
inline constexpr QLatin1String ActiveOutputName{"activeOutputName"};
}

/** Where each widget serves dev.xarbit.appgrid.Plasmoid (src/dbus), so
 *  the standalone daemon can ask it to run an in-process action that needs a
 *  live Plasma::Applet + corona — which
 *  the daemon's own process lacks. Pinning to the Task Manager (with activities)
 *  goes through Kicker's ContainmentInterface, reachable only with an applet. */
namespace PlasmoidDbus
{
inline constexpr QLatin1String Service{APPGRID_APP_ID ".plasmoid"};
inline constexpr QLatin1String Path{"/Plasmoid"};
// Per-instance object path so the daemon can address one specific plasmoid's
// button. Each plasmoid (either variant) registers its service here (and shares Path).
inline QString pathFor(const QString &appletId)
{
    return Path + QLatin1String("/") + appletId;
}
}
}
