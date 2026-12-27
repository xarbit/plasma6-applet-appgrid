/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "system/standaloneclient.h"

#include "appgrid_debug.h"
#include "appgridbuildid.h"
#include "common/dbusnames.h"
#include "standaloneinterface.h"
#include "system/applauncher.h"
#include "system/standalonecli.h"

#include <KIO/CommandLauncherJob>
#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusServiceWatcher>
#include <QEventLoop>
#include <QFile>
#include <QProcess>
#include <QStandardPaths>
#include <QTimer>

#include <utility>

namespace
{
// How long a stale daemon gets to let go of the bus name after Quit before
// ours is launched over it with --replace.
constexpr int kReplaceTimeoutMs = 3000;

// Wait in a local event loop - this process's own D-Bus objects keep
// answering meanwhile - until @p call answers.
void waitFor(const QDBusPendingCall &call)
{
    QDBusPendingCallWatcher watcher(call);
    if (watcher.isFinished()) {
        return;
    }
    QEventLoop loop;
    QObject::connect(&watcher, &QDBusPendingCallWatcher::finished, &loop, &QEventLoop::quit);
    loop.exec();
}
}

void StandaloneClient::trigger(const QString &dbusMethod, const QStringList &launchArgs, const QVariantList &dbusArgs)
{
    const Request request{dbusMethod, launchArgs, dbusArgs};
    // A stale daemon is being replaced: the request waits for the new one.
    if (m_phase == Phase::Replacing) {
        m_queue.append(request);
        return;
    }
    // Whether the daemon holds its name, known without waiting on the bus
    // (BusPresence): before its first answer, the request waits for it.
    const BusPresence &daemonPresence = presence();
    if (!daemonPresence.answered()) {
        m_awaitingPresence.append(request);
        return;
    }
    auto bus = QDBusConnection::sessionBus();
    if (!daemonPresence.present()) {
        start(request);
        return;
    }
    // Found current, then a new build was installed (an upgrade, with
    // plasmashell keeping this client): checked again, so this client
    // replaces the old daemon through activation. Kept as current, the old
    // daemon caught the call itself and launched the new build outside the
    // unit and its slice until the next login (review 2026-12-15, D1-OP).
    if (m_phase == Phase::Current && installedBuildId() != m_checkedFor) {
        m_phase = Phase::Unchecked;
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
    // Asked of the daemon holding the name now, by its unique name: a stale
    // one is told to quit by the same, not whoever holds the name by then -
    // another client's replace may have started the fresh one meanwhile
    // (review 2026-12-14 second round, D3-GLM). A reply does not say who
    // sent it.
    const QString probed = daemonPresence.owner();
    StandaloneInterface daemon(probed.isEmpty() ? QString(AppGrid::Dbus::Service) : probed, AppGrid::Dbus::Path, bus);
    daemon.setTimeout(AppGrid::Dbus::CallTimeoutMs);
    // Owned by m_context (set after construction, where the static analyzer
    // sees it), deleted when it answers.
    auto *watcher = new QDBusPendingCallWatcher(daemon.BuildId());
    watcher->setParent(&m_context);
    QObject::connect(watcher, &QDBusPendingCallWatcher::finished, &m_context, [this, probed](QDBusPendingCallWatcher *finished) {
        finished->deleteLater();
        const QDBusPendingReply<QString> buildId = *finished;
        const QString installed = installedBuildId();
        // A daemon without BuildId predates it: stale. One that answers is
        // stale when it is not the installed build - whatever this client is
        // (QA4). Replaced once per installed build: a replacement that still
        // differs (a broken install) is taken, not replaced on every trigger
        // (review 2026-12-14, D1-GLM).
        const bool stale = isStale(buildId, installed);
        if (stale && m_replacedFor != installed) {
            replace(installed, probed);
            return;
        }
        if (stale) {
            qCWarning(APPGRID) << "the AppGrid daemon is not the installed build after a restart:" << buildId.value() << "!=" << installed;
        }
        m_phase = Phase::Current;
        m_checkedFor = installed;
        for (const Request &queued : std::exchange(m_queue, {})) {
            call(queued);
        }
    });
}

BusPresence &StandaloneClient::presence()
{
    if (!m_presence) {
        m_presence = std::make_unique<BusPresence>(AppGrid::Dbus::Service);
        // Requests made before the bus answered go now, in order.
        QObject::connect(m_presence.get(), &BusPresence::answeredChanged, &m_context, [this] {
            for (const Request &request : std::exchange(m_awaitingPresence, {})) {
                trigger(request.dbusMethod, request.launchArgs, request.dbusArgs);
            }
        });
    }
    return *m_presence;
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

bool StandaloneClient::isStale(const QDBusPendingReply<QString> &buildId, const QString &installedBuild)
{
    const bool unknownMethod = buildId.isError() && buildId.error().type() == QDBusError::UnknownMethod;
    return unknownMethod || (buildId.isValid() && buildId.value() != installedBuild);
}

void StandaloneClient::forward(const QString &dbusMethod, const QVariantList &dbusArgs)
{
    auto bus = QDBusConnection::sessionBus();
    const QString owner = bus.interface()->serviceOwner(AppGrid::Dbus::Service);
    if (!owner.isEmpty() && bus.interface()->activatableServiceNames().value().contains(AppGrid::Dbus::Service)) {
        // The daemon found stale is asked to quit by its unique name (as
        // trigger() asks it); once the name is free, the call below starts
        // the installed build through the unit - in its slice - and is
        // delivered to it. Not current, the old daemon launched the new
        // build itself, outside the unit (review 2026-12-15, D1-OP).
        StandaloneInterface probed(owner, AppGrid::Dbus::Path, bus);
        probed.setTimeout(AppGrid::Dbus::CallTimeoutMs);
        const QDBusPendingReply<QString> buildId = probed.BuildId();
        waitFor(buildId);
        if (isStale(buildId, installedBuildId())) {
            QDBusServiceWatcher released(AppGrid::Dbus::Service, bus, QDBusServiceWatcher::WatchForUnregistration);
            QEventLoop loop;
            QObject::connect(&released, &QDBusServiceWatcher::serviceUnregistered, &loop, &QEventLoop::quit);
            QTimer::singleShot(kReplaceTimeoutMs, &loop, &QEventLoop::quit);
            waitFor(probed.Quit());
            if (bus.interface()->isServiceRegistered(AppGrid::Dbus::Service)) {
                loop.exec();
            }
            // One that did not let go gets the call: it hands over itself.
        }
    }
    StandaloneInterface daemon(AppGrid::Dbus::Service, AppGrid::Dbus::Path, bus);
    const QDBusPendingCall delivered = daemon.asyncCallWithArgumentList(dbusMethod, dbusArgs);
    waitFor(delivered);
    if (delivered.isError()) {
        qCWarning(APPGRID).noquote() << "the AppGrid daemon refused" << dbusMethod << ":" << delivered.error().message();
    }
}

QString StandaloneClient::installedBuildId()
{
    QFile file(QStandardPaths::locate(QStandardPaths::GenericDataLocation, QLatin1String(APPGRID_APP_ID "/build-id")));
    const QString installed = file.open(QIODevice::ReadOnly) ? QString::fromUtf8(file.readAll()).trimmed() : QString();
    return installed.isEmpty() ? QStringLiteral(APPGRID_BUILD_ID) : installed;
}

void StandaloneClient::replace(const QString &installedBuild, const QString &staleOwner)
{
    // To the stale daemon itself, by its unique name (D3-GLM, see trigger()).
    StandaloneInterface(staleOwner.isEmpty() ? QString(AppGrid::Dbus::Service) : staleOwner, AppGrid::Dbus::Path, QDBusConnection::sessionBus()).Quit();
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
        // The rest go once ours holds the name.
        auto delivered = std::make_shared<QMetaObject::Connection>();
        *delivered = QObject::connect(&presence(), &BusPresence::ownerChanged, &m_context, [delivered, pending](const QString &owner) {
            if (owner.isEmpty()) {
                return;
            }
            QObject::disconnect(*delivered);
            for (const Request &request : pending) {
                call(request);
            }
        });
    };
#ifdef APPGRID_DBUS_ACTIVATION
    // Once the old daemon has let go of the name, a call to it starts ours
    // through the activation unit - in the session's slice, like any other
    // start - and is delivered to it.
    auto *timeout = new QTimer(&m_context);
    timeout->setSingleShot(true);
    auto released = std::make_shared<QMetaObject::Connection>();
    // Whichever path comes first ends the other: deleteLater() alone left
    // the timer running, and its launch() could follow the delivery below
    // (review 2026-12-14, D4-DS).
    const auto finish = [released, timeout]() {
        timeout->stop();
        QObject::disconnect(*released);
        QObject::disconnect(timeout, &QTimer::timeout, nullptr, nullptr);
        timeout->deleteLater();
    };
    *released = QObject::connect(&presence(), &BusPresence::ownerChanged, &m_context, [this, finish](const QString &owner) {
        if (!owner.isEmpty()) {
            return;
        }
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

void StandaloneClient::prewarm()
{
    // StartServiceByName starts it where it is activatable and answers at
    // once where it runs; where it is not (the universal build) the binary.
    QDBusMessage start = QDBusMessage::createMethodCall(QStringLiteral("org.freedesktop.DBus"),
                                                        QStringLiteral("/org/freedesktop/DBus"),
                                                        QStringLiteral("org.freedesktop.DBus"),
                                                        QStringLiteral("StartServiceByName"));
    start << QString(AppGrid::Dbus::Service) << 0u;
    auto *watcher = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(start));
    QObject::connect(watcher, &QDBusPendingCallWatcher::finished, watcher, [](QDBusPendingCallWatcher *call) {
        call->deleteLater();
        if (!call->isError()) {
            return;
        }
        if (call->error().type() == QDBusError::ServiceUnknown) {
            // Said when it fails, as the other way does (review 2026-12-27,
            // D4-DS).
            if (!QProcess::startDetached(AppGrid::Standalone::Executable, {AppGrid::Standalone::FlagDaemon})) {
                qCWarning(APPGRID) << "could not prewarm the launcher: cannot start" << AppGrid::Standalone::Executable;
            }
        } else {
            // A broken unit, a binary gone: the first open starts it and
            // says why if it cannot (review 2026-12-22, D6).
            qCWarning(APPGRID) << "could not prewarm the launcher:" << call->error().message();
        }
    });
}

void StandaloneClient::openSettings(const QString &plasmoidId, const QString &program)
{
    AppLauncher::start(new KIO::CommandLauncherJob(program, ownerLaunchArgs(plasmoidId, {AppGrid::Standalone::FlagConfigure})));
}

void StandaloneClient::triggerAsOwner(const QString &plasmoidId, const QString &dbusMethod, const QStringList &extraFlags)
{
    // The id reaches a running daemon as the D-Bus method arg and a cold start as
    // a launch flag, so either way it learns which plasmoid this came from.
    trigger(dbusMethod, ownerLaunchArgs(plasmoidId, extraFlags), {plasmoidId});
}
