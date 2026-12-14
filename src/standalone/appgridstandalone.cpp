/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "appgridstandalone.h"

#include "appgridbuildid.h"

#include "appgridconstants.h"
#include "standaloneadaptor.h"
#include "standaloneinterface.h"

#include <QDBusConnection>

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

// These run in a second appgrid process that exits straight after, so they
// send without waiting for a reply (so there is no result to report). The origin plasmoid id (empty for a
// terminal launch) tells the running daemon whose button its settings edit.
void AppGridStandalone::callToggleOnRunningInstance(const QString &plasmoidId)
{
    StandaloneInterface daemon(serviceName(), objectPath(), QDBusConnection::sessionBus());
    daemon.ToggleFor(plasmoidId);
}

void AppGridStandalone::callToggleCompactOnRunningInstance(const QString &plasmoidId)
{
    StandaloneInterface daemon(serviceName(), objectPath(), QDBusConnection::sessionBus());
    daemon.ToggleCompactFor(plasmoidId);
}

void AppGridStandalone::callConfigureOnRunningInstance(const QString &plasmoidId)
{
    StandaloneInterface daemon(serviceName(), objectPath(), QDBusConnection::sessionBus());
    daemon.ConfigureFor(plasmoidId);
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

void AppGridStandalone::ToggleFor(const QString &plasmoidId)
{
    request([this, plasmoidId] {
        Q_EMIT toggleRequested(plasmoidId);
    });
}

void AppGridStandalone::ToggleCompactFor(const QString &plasmoidId)
{
    request([this, plasmoidId] {
        Q_EMIT toggleCompactRequested(plasmoidId);
    });
}

void AppGridStandalone::ConfigureFor(const QString &plasmoidId)
{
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
