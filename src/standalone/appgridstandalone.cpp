/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "appgridstandalone.h"

#include "appgridbuildid.h"

#include "common/dbusnames.h"
#include "standaloneadaptor.h"
#include "standaloneinterface.h"
#include "system/applauncher.h"
#include "system/standalonecli.h"
#include "system/standaloneclient.h"

#include <KIO/CommandLauncherJob>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QFile>

AppGridStandalone::AppGridStandalone(QObject *parent)
    : QObject(parent)
{
}

QString AppGridStandalone::serviceName()
{
    return AppGrid::Dbus::Service;
}

QString AppGridStandalone::objectPath()
{
    return AppGrid::Dbus::Path;
}

bool AppGridStandalone::registerService()
{
    auto bus = QDBusConnection::sessionBus();
    // Export the interface before claiming the name, so a client that races in
    // right after the name lands finds the object live. Once: --replace calls
    // this again while the old daemon lets the name go, and a second
    // registerObject() on the same path fails before the name is ever tried.
    if (!m_exported) {
        new StandaloneAdaptor(this);
        if (!bus.registerObject(objectPath(), this, QDBusConnection::ExportAdaptors)) {
            return false;
        }
        m_exported = true;
    }
    return bus.registerService(serviceName());
}

// These run in a second appgrid process, which exits once the request is
// delivered (StandaloneClient::forward: a stale daemon is replaced through
// activation first). The origin plasmoid id (empty for a terminal launch)
// tells the running daemon whose button its settings edit.
void AppGridStandalone::askRunningInstanceToQuit()
{
    auto bus = QDBusConnection::sessionBus();
    const QString owner = bus.interface()->serviceOwner(serviceName());
    if (owner.isEmpty()) {
        return;
    }
    // Sent on its own: the call below goes out before the caller polls.
    bus.call(QDBusMessage::createMethodCall(owner, objectPath(), QString::fromLatin1(StandaloneInterface::staticInterfaceName()), QStringLiteral("Quit")),
             QDBus::NoBlock);
}

void AppGridStandalone::callToggleOnRunningInstance(const QString &plasmoidId)
{
    StandaloneClient::forward(AppGrid::Dbus::MethodToggle, {plasmoidId});
}

void AppGridStandalone::callToggleCompactOnRunningInstance(const QString &plasmoidId)
{
    StandaloneClient::forward(AppGrid::Dbus::MethodToggleCompact, {plasmoidId});
}

void AppGridStandalone::callConfigureOnRunningInstance(const QString &plasmoidId)
{
    StandaloneClient::forward(AppGrid::Dbus::MethodConfigure, {plasmoidId});
}

void AppGridStandalone::holdRequests()
{
    m_holding = true;
}

void AppGridStandalone::releaseRequests()
{
    m_holding = false;
    const auto held = std::exchange(m_held, {});
    for (const auto &emitIt : held) {
        emitIt();
    }
}

void AppGridStandalone::request(std::function<void()> emitIt)
{
    if (m_holding) {
        m_held.append(std::move(emitIt));
    } else {
        emitIt();
    }
}

void AppGridStandalone::Show()
{
    // Stale, it would show the old build's window (review 2026-12-14 second
    // round, D1-GLM). Hide needs no hand-over: hiding the old window is fine.
    if (handedOver(StandaloneClient::ownerLaunchArgs(QString(), {}))) {
        return;
    }
    request([this] {
        Q_EMIT showRequested();
    });
}

void AppGridStandalone::Hide()
{
    request([this] {
        Q_EMIT hideRequested();
    });
}

bool AppGridStandalone::isStale(bool binaryReplaced, const QString &ownBuild, const QString &installedBuild)
{
    return binaryReplaced && !installedBuild.isEmpty() && installedBuild != ownBuild;
}

bool AppGridStandalone::executableReplaced(const QString &exeLink)
{
    // The kernel marks the link of a process whose binary was unlinked - a
    // package upgrade replaces the file - with " (deleted)".
    return QFile::symLinkTarget(exeLink).endsWith(QLatin1String(" (deleted)"));
}

void AppGridStandalone::setHandOver(std::function<bool()> stale, std::function<void(const QStringList &)> launch)
{
    m_stale = std::move(stale);
    m_launch = std::move(launch);
}

bool AppGridStandalone::handedOver(const QStringList &flags)
{
    const bool stale = m_stale ? m_stale() : isStale(executableReplaced(), QStringLiteral(APPGRID_BUILD_ID), StandaloneClient::installedBuildId());
    if (!stale) {
        return false;
    }
    QStringList args = flags;
    args << AppGrid::Standalone::FlagReplace;
    if (m_launch) {
        m_launch(args);
    } else {
        AppLauncher::start(new KIO::CommandLauncherJob(AppGrid::Standalone::Executable, args));
    }
    // The new one polls for the name; this one lets go of it by quitting.
    Q_EMIT quitRequested();
    return true;
}

void AppGridStandalone::ToggleFor(const QString &plasmoidId)
{
    if (handedOver(StandaloneClient::ownerLaunchArgs(plasmoidId, {}))) {
        return;
    }
    request([this, plasmoidId] {
        Q_EMIT toggleRequested(plasmoidId);
    });
}

void AppGridStandalone::ToggleCompactFor(const QString &plasmoidId)
{
    if (handedOver(StandaloneClient::ownerLaunchArgs(plasmoidId, {AppGrid::Standalone::FlagCompact}))) {
        return;
    }
    request([this, plasmoidId] {
        Q_EMIT toggleCompactRequested(plasmoidId);
    });
}

void AppGridStandalone::ConfigureFor(const QString &plasmoidId)
{
    if (handedOver(StandaloneClient::ownerLaunchArgs(plasmoidId, {AppGrid::Standalone::FlagConfigure}))) {
        return;
    }
    request([this, plasmoidId] {
        Q_EMIT configureRequested(plasmoidId);
    });
}

void AppGridStandalone::openSettings()
{
    Q_EMIT openSettingsRequested();
}

QString AppGridStandalone::Version() const
{
    return QStringLiteral(APPGRID_VERSION);
}

QString AppGridStandalone::BuildId() const
{
    return QStringLiteral(APPGRID_BUILD_ID);
}

void AppGridStandalone::Quit()
{
    Q_EMIT quitRequested();
}
