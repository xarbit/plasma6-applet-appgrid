/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include <QDBusPendingCallWatcher>
#include <QDBusServiceWatcher>
#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantList>

#include <memory>

/**
 * How a plasmoid reaches the standalone `appgrid` daemon: call a method on the
 * running instance, or start it. Where the build installs the D-Bus/systemd
 * activation units, starting is the call itself: the bus starts the daemon
 * through appgrid.service, in the session's slice (Slice=session.slice), so
 * it keeps its share of the CPU under load. Elsewhere (the universal build)
 * the binary is launched with the matching command-line flags.
 *
 * A running daemon that is not the installed build (left over from an
 * upgrade) is asked to quit and replaced by the installed one: by activation
 * once its bus name is free, or - if it does not let go in time, or there are
 * no units - by launching it with --replace. The daemon is held to the
 * installed build, not to this client's: after an upgrade plasmashell keeps
 * the old core loaded, so the client may be the stale one, and a daemon as
 * old as it is still stale (QA 2026-12-14, QA4).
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

    /** The installed build's id (the file the build installs), or this
     *  client's own when there is none (a run from the build tree). */
    [[nodiscard]] static QString installedBuildId();

private:
    struct Request {
        QString dbusMethod;
        QStringList launchArgs;
        QVariantList dbusArgs;
    };
    // Call the running daemon, which is current.
    static void call(const Request &request);
    // Start the daemon (activation, or a launch) with @p request.
    void start(const Request &request);
    // Replace the stale daemon by @p installedBuild and deliver the queue to
    // the new one.
    void replace(const QString &installedBuild);

    // Where the client is with the running daemon (review 2026-12-14,
    // R2-DS (D): five flags and two lists encoded this):
    enum class Phase {
        Unchecked, // its version not asked yet (or a new one started)
        Probing, // asked, the reply not in: requests queue
        Current, // the installed build: requests go straight to it
        Replacing, // a stale one quits: requests queue for the new one
    };
    Phase m_phase = Phase::Unchecked;
    // Requests not delivered yet, in order: while probing or replacing.
    QList<Request> m_queue;
    // The installed build a stale daemon was last replaced for: a daemon that
    // still differs from it is not replaced again (no loop), until another
    // build is installed.
    QString m_replacedFor;
    // Whether the daemon holds its bus name, as the bus last said. Asked once,
    // asynchronously, then followed by a QDBusServiceWatcher: asking on every
    // press (isServiceRegistered) blocked plasmashell's GUI thread for up to
    // the bus's 25 s timeout (review 2026-12-14 second round, D1-DS).
    enum class Presence {
        Unknown,
        Running,
        Absent,
    };
    Presence m_presence = Presence::Unknown;
    bool m_presenceAsked = false;
    QDBusServiceWatcher m_presenceWatcher;
    std::unique_ptr<QDBusPendingCallWatcher> m_presenceAnswer;
    // Requests made before the bus answered: delivered once it has.
    QList<Request> m_awaitingPresence;
    // Ask the bus once and follow the name from then on.
    void followPresence();
    // Context of the probe's reply handler: it dies with this client.
    QObject m_context;
};
