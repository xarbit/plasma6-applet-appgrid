/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "standaloneclient.h"

#include "appgrid_debug.h"
#include "appgridbuildid.h"
#include "appgridconstants.h"
#include "applauncher.h"
#include "standaloneinterface.h"

#include <KIO/CommandLauncherJob>
#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusServiceWatcher>
#include <QFile>
#include <QStandardPaths>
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
    const Request request{dbusMethod, launchArgs, dbusArgs};
    // A stale daemon is being replaced: the request waits for the new one.
    if (m_phase == Phase::Replacing) {
        m_queue.append(request);
        return;
    }
    followPresence();
    if (m_presence == Presence::Unknown) {
        m_awaitingPresence.append(request);
        return;
    }
    auto bus = QDBusConnection::sessionBus();
    if (m_presence == Presence::Absent) {
        start(request);
        return;
    }
    if (m_phase == Phase::Current) {
        call(request);
        return;
    }
    m_queue.append(request);
    if (m_phase == Phase::Probing) {
        return; // the probe running delivers it
    }
    // Detect a stale daemon left over from an upgrade: not the installed
    // build. Checked once and kept; checked again after a replace (so the
    // fresh instance is validated). Asynchronous: this runs in plasmashell,
    // which must never wait on the daemon. On a timeout it is taken as it is.
    m_phase = Phase::Probing;
    StandaloneInterface daemon(AppGrid::Dbus::Service, AppGrid::Dbus::Path, bus);
    daemon.setTimeout(AppGrid::Dbus::CallTimeoutMs);
    // Owned by m_context (set after construction, where the static analyzer
    // sees it), deleted when it answers.
    auto *watcher = new QDBusPendingCallWatcher(daemon.BuildId());
    watcher->setParent(&m_context);
    QObject::connect(watcher, &QDBusPendingCallWatcher::finished, &m_context, [this](QDBusPendingCallWatcher *finished) {
        finished->deleteLater();
        const QDBusPendingReply<QString> buildId = *finished;
        const QString installed = installedBuildId();
        // A daemon without BuildId predates it: stale. One that answers is
        // stale when it is not the installed build - whatever this client is
        // (QA4). Replaced once per installed build: a replacement that still
        // differs (a broken install) is taken, not replaced on every trigger
        // (review 2026-12-14, D1-GLM).
        const bool unknownMethod = buildId.isError() && buildId.error().type() == QDBusError::UnknownMethod;
        const bool stale = unknownMethod || (buildId.isValid() && buildId.value() != installed);
        if (stale && m_replacedFor != installed) {
            replace(installed);
            return;
        }
        if (stale) {
            qCWarning(APPGRID) << "the AppGrid daemon is not the installed build after a restart:" << buildId.value() << "!=" << installed;
        }
        m_phase = Phase::Current;
        for (const Request &queued : std::exchange(m_queue, {})) {
            call(queued);
        }
    });
}

void StandaloneClient::followPresence()
{
    if (m_presenceAsked) {
        return;
    }
    m_presenceAsked = true;
    auto bus = QDBusConnection::sessionBus();
    m_presenceWatcher.setConnection(bus);
    m_presenceWatcher.setWatchMode(QDBusServiceWatcher::WatchForRegistration | QDBusServiceWatcher::WatchForUnregistration);
    m_presenceWatcher.addWatchedService(AppGrid::Dbus::Service);
    QObject::connect(&m_presenceWatcher, &QDBusServiceWatcher::serviceRegistered, &m_context, [this] {
        m_presence = Presence::Running;
    });
    QObject::connect(&m_presenceWatcher, &QDBusServiceWatcher::serviceUnregistered, &m_context, [this] {
        m_presence = Presence::Absent;
    });
    const QDBusMessage ask = QDBusMessage::createMethodCall(QStringLiteral("org.freedesktop.DBus"),
                                                            QStringLiteral("/org/freedesktop/DBus"),
                                                            QStringLiteral("org.freedesktop.DBus"),
                                                            QStringLiteral("NameHasOwner"))
        << QString(AppGrid::Dbus::Service);
    m_presenceAnswer = std::make_unique<QDBusPendingCallWatcher>(bus.asyncCall(ask, AppGrid::Dbus::CallTimeoutMs));
    QObject::connect(m_presenceAnswer.get(), &QDBusPendingCallWatcher::finished, &m_context, [this](QDBusPendingCallWatcher *finished) {
        const QDBusPendingReply<bool> owned = *finished;
        // The watcher may have answered first; the bus's word does not undo it.
        // No answer (a hung bus): take it as absent - starting goes through
        // activation, which finds a running daemon itself.
        if (m_presence == Presence::Unknown) {
            m_presence = owned.isValid() && owned.value() ? Presence::Running : Presence::Absent;
        }
        for (const Request &request : std::exchange(m_awaitingPresence, {})) {
            trigger(request.dbusMethod, request.launchArgs, request.dbusArgs);
        }
    });
}

void StandaloneClient::call(const Request &request)
{
    StandaloneInterface daemon(AppGrid::Dbus::Service, AppGrid::Dbus::Path, QDBusConnection::sessionBus());
    // A refused or lost call is logged, not dropped unseen (review
    // 2026-12-14 second round, D7-DS). The watcher deletes itself when it
    // answers; the application owns it until then (set after construction,
    // where the static analyzer sees it).
    auto *answer = new QDBusPendingCallWatcher(daemon.asyncCallWithArgumentList(request.dbusMethod, request.dbusArgs));
    answer->setParent(QCoreApplication::instance());
    const QString method = request.dbusMethod;
    QObject::connect(answer, &QDBusPendingCallWatcher::finished, answer, [method](QDBusPendingCallWatcher *finished) {
        finished->deleteLater();
        if (finished->isError()) {
            qCWarning(APPGRID).noquote() << "the AppGrid daemon refused" << method << ":" << finished->error().message();
        }
    });
}

void StandaloneClient::start(const Request &request)
{
#ifdef APPGRID_DBUS_ACTIVATION
    // A method call to the activatable name starts the installed build via the
    // D-Bus/systemd .service unit, then delivers the call — no explicit launch and
    // no single-instance race. The unit starts it with --daemon (it stays hidden),
    // and this queued method drives the window.
    // A failed activation (a broken unit, a removed binary, a start past the
    // unit's timeout) was dropped: the button did nothing, nothing said why.
    // Logged, so the journal does (review 2026-12-13, Z7-GLM).
    StandaloneInterface daemon(AppGrid::Dbus::Service, AppGrid::Dbus::Path, QDBusConnection::sessionBus());
    // Owned by m_context, deleted when it answers (see the probe above).
    auto *activation = new QDBusPendingCallWatcher(daemon.asyncCallWithArgumentList(request.dbusMethod, request.dbusArgs));
    activation->setParent(&m_context);
    const QString method = request.dbusMethod;
    QObject::connect(activation, &QDBusPendingCallWatcher::finished, &m_context, [method](QDBusPendingCallWatcher *activated) {
        activated->deleteLater();
        if (activated->isError()) {
            qCWarning(APPGRID) << "could not start the AppGrid daemon for" << method << ":" << activated->error().message();
        }
    });
#else
    // No activation unit (e.g. the relocatable universal build): launch the binary
    // with the matching flags; it registers the service and acts on them on start.
    AppLauncher::start(new KIO::CommandLauncherJob(AppGrid::Standalone::Executable, request.launchArgs));
#endif
}

QString StandaloneClient::installedBuildId()
{
    QFile file(QStandardPaths::locate(QStandardPaths::GenericDataLocation, QLatin1String(APPGRID_APP_ID "/build-id")));
    const QString installed = file.open(QIODevice::ReadOnly) ? QString::fromUtf8(file.readAll()).trimmed() : QString();
    return installed.isEmpty() ? QStringLiteral(APPGRID_BUILD_ID) : installed;
}

void StandaloneClient::replace(const QString &installedBuild)
{
    auto bus = QDBusConnection::sessionBus();
    StandaloneInterface(AppGrid::Dbus::Service, AppGrid::Dbus::Path, bus).Quit();
    // Requests made meanwhile join the queue; all of it goes to the new
    // daemon. The new one is checked again on the next request.
    m_phase = Phase::Replacing;
    m_replacedFor = installedBuild;

    // Ours launched over the old one: the first request's launch flags start
    // it, the rest go to it once it holds the name (they were dropped:
    // review 2026-12-14, D4-DS = D2-GLM).
    const auto launch = [this]() {
        m_phase = Phase::Unchecked;
        QList<Request> pending = std::exchange(m_queue, {});
        if (pending.isEmpty()) {
            return;
        }
        QStringList args = pending.takeFirst().launchArgs;
        args << AppGrid::Standalone::FlagReplace;
        AppLauncher::start(new KIO::CommandLauncherJob(AppGrid::Standalone::Executable, args));
        if (pending.isEmpty()) {
            return;
        }
        auto *owner = new QDBusServiceWatcher(AppGrid::Dbus::Service, QDBusConnection::sessionBus(), QDBusServiceWatcher::WatchForOwnerChange, &m_context);
        QObject::connect(owner,
                         &QDBusServiceWatcher::serviceOwnerChanged,
                         &m_context,
                         [owner, pending](const QString &, const QString &, const QString &newOwner) {
                             if (newOwner.isEmpty()) {
                                 return;
                             }
                             QObject::disconnect(owner, &QDBusServiceWatcher::serviceOwnerChanged, nullptr, nullptr);
                             owner->deleteLater();
                             for (const Request &request : pending) {
                                 call(request);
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
        m_phase = Phase::Unchecked;
        for (const Request &request : std::exchange(m_queue, {})) {
            call(request);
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
