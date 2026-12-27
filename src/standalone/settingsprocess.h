/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include <QObject>
#include <QString>

class QApplication;

/**
 * The settings window's own process: `appgrid --configure`, named
 * appgrid-cfg in a process list. The widgets and
 * the daemon start it; it needs no daemon, and when the window closes it
 * ends, and everything it held goes back to the system. In the daemon, every
 * opening of the window left about 2 MB behind that never came back, and a
 * Panel widget's "Configure" started a whole launcher only to show it
 * (docs/memory.md).
 *
 * One at a time: a second launch hands the widget it is for, and the
 * activation token it was started with, to the one that runs, and leaves.
 * Everything the window edits is shared through files every AppGrid process
 * follows (SharedSettings, LaunchStateStore, the menu files) or reaches the
 * widget over D-Bus (PlasmoidClient), as from the daemon before.
 */
class SettingsProcess : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "dev.xarbit.appgrid.Settings")

public:
    /** Runs the settings window for the widget @p plasmoidId (empty: none)
     *  until it closes, or hands it to the one already open. */
    static int run(QApplication &app, const QString &plasmoidId);

    /** Claims the settings' D-Bus name for this process; false when another
     *  has it. */
    bool claim();

    /** What became of a launch handed over (handOver()). */
    enum class HandOver {
        Taken, ///< the process that has the name took it
        NoneThere, ///< no process has the name (it may be going away)
        Hung, ///< one has it, but did not answer in time: no use asking again
    };
    /** Hands @p plasmoidId and this launch's activation token to the process
     *  that has the name. */
    static HandOver handOver(const QString &plasmoidId);
    /** Lets the name go: the window is closing. */
    void release();

public Q_SLOTS:
    /** Another launch: show the window for @p plasmoidId, raised with
     *  @p activationToken. */
    Q_SCRIPTABLE void Show(const QString &plasmoidId, const QString &activationToken);

Q_SIGNALS:
    void showRequested(const QString &plasmoidId, const QString &activationToken);
};
