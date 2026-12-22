/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include "system/buspresence.h"
#include "system/standalonecli.h"

#include <QDBusPendingReply>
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
 * old as it is still stale (QA 2026-12-14, QA4). A daemon found current is
 * checked again once another build is installed: plasmashell keeps this
 * client across the upgrade (review 2026-12-15, D1-OP).
 *
 * The daemon also checks itself (AppGridStandalone::isStale), for calls
 * that come through no client - D-Bus callers, a client too old to probe.
 * The two rules differ on purpose: this one holds any daemon to the
 * installed build, a pre-release one without BuildId included, and replaces it
 * through activation, in the unit; the daemon hands over only once an
 * upgrade replaced its binary, so one run from a build tree never does
 * (review 2026-12-15, D12-SO).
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
    /** Open the settings window for the widget @p plasmoidId (empty: none),
     *  in a process of its own (appgrid --configure, SettingsProcess): no
     *  daemon needed. Through KIO, which passes the window activation on.
     *  @p program: the daemon starts its own binary, a widget the installed
     *  one. */
    static void openSettings(const QString &plasmoidId, const QString &program = AppGrid::Standalone::Executable);
    /** Start the daemon, hidden, if none runs: a Launcher widget that just
     *  came (at login, added, swapped in by Alternatives) has it ready before
     *  its first opening. Through its unit where installed, else the binary.
     *  Never waits on the bus: the caller is plasmashell. */
    static void prewarm();

    /** The installed build's id (the file the build installs), or this
     *  client's own when there is none (a run from the build tree). */
    [[nodiscard]] static QString installedBuildId();

    /** For `appgrid` run while the daemon runs (the global shortcut starts
     *  it): call @p dbusMethod with @p dbusArgs on the daemon, held to the
     *  installed build as trigger() holds it - a stale one is asked to quit
     *  and, where activation units are installed, the call starts the
     *  installed build through them. Waits until it is delivered: the
     *  process exits after. */
    static void forward(const QString &dbusMethod, const QVariantList &dbusArgs);

private:
    struct Request {
        QString dbusMethod;
        QStringList launchArgs;
        QVariantList dbusArgs;
    };
    // Call the running daemon, which is current.
    static void call(const Request &request);
    // A daemon's answer to BuildId says it is stale: from before BuildId,
    // or not @p installedBuild.
    [[nodiscard]] static bool isStale(const QDBusPendingReply<QString> &buildId, const QString &installedBuild);
    // Start the daemon (activation, or a launch) with @p request.
    void start(const Request &request);
    // Replace the stale daemon - @p staleOwner, its unique bus name - by
    // @p installedBuild and deliver the queue to the new one.
    void replace(const QString &installedBuild, const QString &staleOwner);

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
    // The installed build when the daemon was found current: another one
    // installed since (an upgrade) checks it again.
    QString m_checkedFor;
    // Whether the daemon holds its bus name, as the bus last said: asked
    // once, asynchronously, on the first trigger, then followed - asking on
    // every press (isServiceRegistered) blocked plasmashell's GUI thread for
    // up to the bus's 25 s timeout (review 2026-12-14 second round, D1-DS;
    // one owner for it, R1-DS (D)).
    std::unique_ptr<BusPresence> m_presence;
    BusPresence &presence();
    // Requests made before the bus answered: delivered once it has.
    QList<Request> m_awaitingPresence;
    // Context of the probe's reply handler: it dies with this client.
    QObject m_context;
};
