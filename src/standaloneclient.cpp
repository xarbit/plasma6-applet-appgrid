/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "standaloneclient.h"

#include "appgridconstants.h"
#include "applauncher.h"
#include "standaloneinterface.h"

#include <KIO/CommandLauncherJob>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>

#include <utility>

void StandaloneClient::trigger(const QString &dbusMethod, const QStringList &launchArgs, const QVariantList &dbusArgs)
{
    auto bus = QDBusConnection::sessionBus();
    const bool running = bus.interface() && bus.interface()->isServiceRegistered(AppGrid::Dbus::Service);
    StandaloneInterface daemon(AppGrid::Dbus::Service, AppGrid::Dbus::Path, bus);

    if (running) {
        const Request request{dbusMethod, launchArgs, dbusArgs};
        if (m_versionChecked) {
            dispatch(request);
            return;
        }
        m_waiting.append(request);
        if (m_versionPending) {
            return;
        }
        // Detect a stale daemon left over from an upgrade - its build differs
        // from ours, so it lacks our D-Bus methods. Checked once and cached;
        // re-checked after a replace (so the fresh instance is re-validated).
        // Asynchronous: a hung daemon must not freeze the panel. On timeout
        // the reply is invalid -> treated as not stale -> we just call it.
        m_versionPending = true;
        daemon.setTimeout(AppGrid::Dbus::CallTimeoutMs);
        auto *watcher = new QDBusPendingCallWatcher(daemon.Version(), &m_context);
        QObject::connect(watcher, &QDBusPendingCallWatcher::finished, &m_context, [this](QDBusPendingCallWatcher *finished) {
            finished->deleteLater();
            const QDBusPendingReply<QString> version = *finished;
            m_stale = version.isValid() && version.value() != QLatin1String(APPGRID_VERSION);
            m_versionChecked = true;
            m_versionPending = false;
            const QList<Request> waiting = std::exchange(m_waiting, {});
            for (const Request &request : waiting) {
                dispatch(request);
                if (!m_versionChecked) {
                    // A stale daemon was just replaced; the rest would only
                    // replace it again.
                    break;
                }
            }
        });
        return;
    }

    // Not running.
#ifdef APPGRID_DBUS_ACTIVATION
    // A method call to the activatable name starts the installed build via the
    // D-Bus/systemd .service unit, then delivers the call — no explicit launch and
    // no single-instance race. The unit starts it with --daemon (it stays hidden),
    // and this queued method drives the window.
    daemon.asyncCallWithArgumentList(dbusMethod, dbusArgs);
#else
    // No activation unit (e.g. the relocatable universal build): launch the binary
    // with the matching flags; it registers the service and acts on them on start.
    AppLauncher::start(new KIO::CommandLauncherJob(AppGrid::Standalone::Executable, launchArgs));
#endif
}

void StandaloneClient::dispatch(const Request &request)
{
    StandaloneInterface daemon(AppGrid::Dbus::Service, AppGrid::Dbus::Path, QDBusConnection::sessionBus());
    if (!m_stale) {
        // Current daemon - invoke the requested method on it (with any args).
        daemon.asyncCallWithArgumentList(request.dbusMethod, request.dbusArgs);
        return;
    }
    // Stale: ask it to quit, then relaunch our build with --replace (it polls
    // for the freed bus name and takes over). Re-validate it next time.
    daemon.Quit();
    m_versionChecked = false;
    QStringList args = request.launchArgs;
    args << AppGrid::Standalone::FlagReplace;
    AppLauncher::start(new KIO::CommandLauncherJob(AppGrid::Standalone::Executable, args));
}

QStringList StandaloneClient::ownerLaunchArgs(const QString &plasmoidId, const QStringList &extraFlags)
{
    QStringList args = extraFlags;
    args << AppGrid::Standalone::FlagPlasmoidId + plasmoidId;
    return args;
}

void StandaloneClient::triggerAsOwner(const QString &plasmoidId, const QString &dbusMethod, const QStringList &extraFlags)
{
    // The id reaches a running daemon as the D-Bus method arg and a cold start as
    // a launch flag, so either way it learns which plasmoid this came from.
    trigger(dbusMethod, ownerLaunchArgs(plasmoidId, extraFlags), {plasmoidId});
}
