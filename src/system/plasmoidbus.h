/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include <QObject>
#include <QString>

/** The plasmoids' presence on the session bus (either variant), for the daemon.
 *
 *  Every instance exports its service object at its own path; one of them
 *  also holds the shared path and the bus name (the corona-only operations:
 *  pin, panel screen). plasmashell's connection owns the name, so it would
 *  outlive the applets: when the instance at the shared path goes, the next
 *  live one takes it over, and the last one gives the name up, so the daemon
 *  sees "no plasmoid" again. */
namespace PlasmoidBus
{
/** Export @p service for the applet @p appletId and claim the name. */
void attach(QObject *service, const QString &appletId);
/** Withdraw @p service; hand the shared path on, or release the name. */
void detach(QObject *service, const QString &appletId);
}
