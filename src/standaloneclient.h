/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantList>

/**
 * How a plasmoid reaches the standalone `appgrid` daemon: call a method on the
 * running instance, or start it. Where the build installs the D-Bus/systemd
 * activation units, starting is the call itself: the bus starts the daemon
 * through appgrid.service, in the session's slice (Slice=session.slice), so
 * it keeps its share of the CPU under load. Elsewhere (the universal build)
 * the binary is launched with the matching command-line flags.
 *
 * A running daemon left over from an upgrade (a different build, missing our
 * methods) is asked to quit and replaced by ours: by activation once its bus
 * name is free, or - if it does not let go in time, or there are no units -
 * by launching ours with --replace.
 */
class StandaloneClient
{
public:
    /** Call @p dbusMethod with @p dbusArgs on the running daemon, or start it
     *  with @p launchArgs. */
    void trigger(const QString &dbusMethod, const QStringList &launchArgs, const QVariantList &dbusArgs = {});
    /** trigger() on behalf of the plasmoid @p plasmoidId, so the daemon knows
     *  which plasmoid owns the launcher session or settings it opens (#191). */
    void triggerAsOwner(const QString &plasmoidId, const QString &dbusMethod, const QStringList &extraFlags = {});

    /** The launch flags for triggerAsOwner(): @p extraFlags and the owner's id. */
    [[nodiscard]] static QStringList ownerLaunchArgs(const QString &plasmoidId, const QStringList &extraFlags);

private:
    struct Request {
        QString dbusMethod;
        QStringList launchArgs;
        QVariantList dbusArgs;
    };
    // Act on @p request now that the running daemon's version is known.
    void dispatch(const Request &request);
    // Replace the stale daemon and deliver @p requests to the new one.
    void replace(const QList<Request> &requests);

    // Cached result of the running daemon's version probe.
    bool m_versionChecked = false;
    bool m_stale = false;
    // The probe is asynchronous (this runs in plasmashell, which must never
    // wait on the daemon): requests made while it runs wait here, in order.
    bool m_versionPending = false;
    QList<Request> m_waiting;
    // A stale daemon is being replaced: requests wait for the new one.
    bool m_replacing = false;
    QList<Request> m_afterReplace;
    // A stale daemon was replaced: the one now running is the installed
    // build, never replaced again for its version.
    bool m_replaced = false;
    // Context of the probe's reply handler: it dies with this client.
    QObject m_context;
};
