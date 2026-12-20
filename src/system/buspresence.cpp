/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "system/buspresence.h"

#include "common/dbusnames.h"

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>

BusPresence::BusPresence(const QString &service, QObject *parent)
    : QObject(parent)
    , m_service(service)
{
    auto bus = QDBusConnection::sessionBus();
    m_watcher.setConnection(bus);
    m_watcher.setWatchMode(QDBusServiceWatcher::WatchForOwnerChange);
    m_watcher.addWatchedService(service);
    connect(&m_watcher, &QDBusServiceWatcher::serviceOwnerChanged, this, [this](const QString &, const QString &, const QString &newOwner) {
        setOwner(newOwner);
    });
    const QDBusMessage ask = QDBusMessage::createMethodCall(QStringLiteral("org.freedesktop.DBus"),
                                                            QStringLiteral("/org/freedesktop/DBus"),
                                                            QStringLiteral("org.freedesktop.DBus"),
                                                            QStringLiteral("GetNameOwner"))
        << service;
    m_firstAnswer = std::make_unique<QDBusPendingCallWatcher>(bus.asyncCall(ask, AppGrid::Dbus::CallTimeoutMs));
    connect(m_firstAnswer.get(), &QDBusPendingCallWatcher::finished, this, [this](QDBusPendingCallWatcher *finished) {
        // The watcher may have answered first; the bus's word does not undo it.
        // An error is "no owner" (NameHasNoOwner), or a bus that did not
        // answer: taken as absent - a call to the name then finds out.
        if (!m_answered) {
            const QDBusPendingReply<QString> owner = *finished;
            setOwner(owner.isValid() ? owner.value() : QString());
        }
    });
}

BusPresence::~BusPresence() = default;

void BusPresence::setOwner(const QString &newOwner)
{
    const bool firstAnswer = !m_answered;
    m_answered = true;
    const bool changed = newOwner != m_owner;
    m_owner = newOwner;
    if (firstAnswer) {
        Q_EMIT answeredChanged();
    }
    if (changed) {
        Q_EMIT ownerChanged(m_owner);
    }
}
