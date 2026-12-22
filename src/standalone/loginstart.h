/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

class KConfig;

/**
 * Whether the launcher starts at login (`appgrid --at-login`, the autostart
 * entry): ready from the start, or only when used. A Panel widget's launcher
 * is its own popup in plasmashell and needs none, and the settings are a
 * process of their own: by default the daemon starts only where a Launcher
 * widget is set up. The setting is daemonAtLogin.
 */
namespace LoginStart
{
enum Mode {
    WithLauncherWidget = 0,
    Always = 1,
    Never = 2,
};

/** A Launcher widget anywhere in Plasma's layout, @p appletsrc (under its
 *  2.0 plugin id or the one before). */
[[nodiscard]] bool launcherWidgetSetUp(const KConfig &appletsrc);

/** Whether to start, for @p mode (daemonAtLogin as read; an unknown value is
 *  the default) and the layout @p appletsrc. */
[[nodiscard]] bool wanted(int mode, const KConfig &appletsrc);

/** The same, read from the user's files: AppGrid's settings and Plasma's
 *  layout. */
[[nodiscard]] bool wanted();
}
