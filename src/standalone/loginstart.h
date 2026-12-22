/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include "system/standalonecli.h"

#include <QObject>
#include <QTimer>

#include <functional>

class KConfig;
class QWindow;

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
    Never = AppGrid::Standalone::DaemonAtLoginNever,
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

/** Whether a daemon started for nothing but being ready may stay: not where
 *  it was started for a Launcher widget (@p mode, the default) and none is
 *  left in @p appletsrc - a switch to the Panel widget, one removed. */
[[nodiscard]] bool mayStay(int mode, const KConfig &appletsrc);
}

/**
 * The daemon leaves when the last Launcher widget goes - removed, or swapped
 * for a Panel widget by Alternatives - a minute after Plasma's layout last
 * changed, with the default setting (LoginStart::mayStay), and not while its
 * window shows. Only on that change: where there was never a Launcher widget,
 * it was started by the shortcut, and stays.
 */
class LoginStartWatch : public QObject
{
    Q_OBJECT

public:
    /** Follows @p window, which owns it; @p leave quits the daemon. */
    LoginStartWatch(QWindow *window, std::function<void()> leave);

    /** How long after the layout last changed it looks: a switch of widgets
     *  has none for a moment. */
    void setDelay(int ms);

private:
    void check();

    QWindow *const m_window;
    const std::function<void()> m_leave;
    // A Launcher widget was there, when it started or since.
    bool m_hadLauncher = false;
    // Due while the window showed: looked at again once it hides.
    bool m_leavePending = false;
    QTimer m_settle;
};
