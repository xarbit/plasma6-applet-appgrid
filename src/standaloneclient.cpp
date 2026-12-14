/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "standaloneclient.h"

#include "appgrid_debug.h"
#include "appgridconstants.h"
#include "applauncher.h"
#include "standaloneinterface.h"

#include <KIO/CommandLauncherJob>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusServiceWatcher>
#include <QTimer>

#include <utility>

#ifdef APPGRID_DBUS_ACTIVATION
namespace
{
// How long a stale daemon gets to let go of the bus name after Quit before
// ours is launched over it with --replace.
constexpr int kReplaceTimeoutMs = 3000;
}
#endif

void StandaloneClient::trigger(const QString &dbusMethod, const QStringList &launchArgs, const QVariantList &dbusArgs)
{
    if (m_replacing) {
        m_afterReplace.append(Request{dbusMethod, launchArgs, dbusArgs});
        return;
    }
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
            // The daemon we replaced a stale one with runs the build installed
            // now: take it whatever its version. After an upgrade plasmashell
            // still holds the old core (the shared library stays loaded), so
            // "different from ours" would replace the new daemon with itself
            // on every trigger (review 2026-12-14, D1-GLM).
            m_stale = version.isValid() && version.value() != QLatin1String(APPGRID_VERSION) && !m_replaced;
            m_versionChecked = true;
            m_versionPending = false;
            const QList<Request> waiting = std::exchange(m_waiting, {});
            if (m_stale) {
                replace(waiting);
                return;
            }
            for (const Request &queued : waiting) {
                dispatch(queued);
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
    // A failed activation (a broken unit, a removed binary, a start past the
    // unit's timeout) was dropped: the button did nothing, nothing said why.
    // Logged, so the journal does (review 2026-12-13, Z7-GLM).
    auto *activation = new QDBusPendingCallWatcher(daemon.asyncCallWithArgumentList(dbusMethod, dbusArgs), &m_context);
    QObject::connect(activation, &QDBusPendingCallWatcher::finished, &m_context, [dbusMethod](QDBusPendingCallWatcher *call) {
        call->deleteLater();
        if (call->isError()) {
            qCWarning(APPGRID) << "could not start the AppGrid daemon for" << dbusMethod << ":" << call->error().message();
        }
    });
#else
    // No activation unit (e.g. the relocatable universal build): launch the binary
    // with the matching flags; it registers the service and acts on them on start.
    AppLauncher::start(new KIO::CommandLauncherJob(AppGrid::Standalone::Executable, launchArgs));
#endif
}

void StandaloneClient::dispatch(const Request &request)
{
    if (m_stale) {
        replace({request});
        return;
    }
    // Current daemon - invoke the requested method on it (with any args).
    StandaloneInterface daemon(AppGrid::Dbus::Service, AppGrid::Dbus::Path, QDBusConnection::sessionBus());
    daemon.asyncCallWithArgumentList(request.dbusMethod, request.dbusArgs);
}

void StandaloneClient::replace(const QList<Request> &requests)
{
    if (requests.isEmpty()) {
        return;
    }
    auto bus = QDBusConnection::sessionBus();
    StandaloneInterface(AppGrid::Dbus::Service, AppGrid::Dbus::Path, bus).Quit();
    // The new daemon is checked again on the next request.
    m_versionChecked = false;
    m_stale = false;
    m_replacing = true;
    m_replaced = true;
    m_afterReplace = requests;

    // Requests made meanwhile are delivered to the new daemon too; the first
    // one's launch flags start it where it has to be launched.
    const auto launch = [this]() {
        m_replacing = false;
        const QList<Request> pending = std::exchange(m_afterReplace, {});
        if (pending.isEmpty()) {
            return;
        }
        QStringList args = pending.first().launchArgs;
        args << AppGrid::Standalone::FlagReplace;
        AppLauncher::start(new KIO::CommandLauncherJob(AppGrid::Standalone::Executable, args));
        // The first request starts ours; the rest go to it once it holds the
        // name (they were dropped: review 2026-12-14, D4-DS = D2-GLM).
        const QList<Request> rest = pending.mid(1);
        if (rest.isEmpty()) {
            return;
        }
        auto *owner = new QDBusServiceWatcher(AppGrid::Dbus::Service, QDBusConnection::sessionBus(), QDBusServiceWatcher::WatchForOwnerChange, &m_context);
        QObject::connect(owner,
                         &QDBusServiceWatcher::serviceOwnerChanged,
                         &m_context,
                         [owner, rest](const QString &, const QString &, const QString &newOwner) {
                             if (newOwner.isEmpty()) {
                                 return;
                             }
                             QObject::disconnect(owner, &QDBusServiceWatcher::serviceOwnerChanged, nullptr, nullptr);
                             owner->deleteLater();
                             StandaloneInterface daemon(AppGrid::Dbus::Service, AppGrid::Dbus::Path, QDBusConnection::sessionBus());
                             for (const Request &request : rest) {
                                 daemon.asyncCallWithArgumentList(request.dbusMethod, request.dbusArgs);
                             }
                         });
    };
#ifdef APPGRID_DBUS_ACTIVATION
    // Once the old daemon has let go of the name, a call to it starts ours
    // through the activation unit - in the session's slice, like any other
    // start - and is delivered to it.
    auto *watcher = new QDBusServiceWatcher(AppGrid::Dbus::Service, bus, QDBusServiceWatcher::WatchForUnregistration, &m_context);
    auto *timeout = new QTimer(&m_context);
    timeout->setSingleShot(true);
    // Whichever path comes first ends the other: deleteLater() alone left
    // the timer running, and its launch() could follow the delivery below
    // (review 2026-12-14, D4-DS).
    const auto finish = [watcher, timeout]() {
        timeout->stop();
        // Only our own signals: a wildcard disconnect also cuts the watcher's
        // destroyed(), which QtDBus uses to drop it from its watch list.
        QObject::disconnect(watcher, &QDBusServiceWatcher::serviceUnregistered, nullptr, nullptr);
        QObject::disconnect(timeout, &QTimer::timeout, nullptr, nullptr);
        watcher->deleteLater();
        timeout->deleteLater();
    };
    QObject::connect(watcher, &QDBusServiceWatcher::serviceUnregistered, &m_context, [this, finish]() {
        finish();
        m_replacing = false;
        const QList<Request> pending = std::exchange(m_afterReplace, {});
        StandaloneInterface daemon(AppGrid::Dbus::Service, AppGrid::Dbus::Path, QDBusConnection::sessionBus());
        for (const Request &request : pending) {
            daemon.asyncCallWithArgumentList(request.dbusMethod, request.dbusArgs);
        }
    });
    // A daemon that does not quit: launch ours over it.
    QObject::connect(timeout, &QTimer::timeout, &m_context, [launch, finish]() {
        finish();
        launch();
    });
    timeout->start(kReplaceTimeoutMs);
#else
    // No activation unit: launch ours with --replace (it polls for the freed
    // bus name and takes over).
    launch();
#endif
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
