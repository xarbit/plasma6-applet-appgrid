/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include <QDBusServiceWatcher>
#include <QObject>
#include <QString>

#include <memory>

class QDBusPendingCallWatcher;

/**
 * Whether a D-Bus service name has an owner on the session bus, and who -
 * known without ever waiting on the bus. Asked once, asynchronously, at
 * construction, then followed by a QDBusServiceWatcher. Until the bus has
 * answered, answered() is false and present() false: a caller that must not
 * mistake "not known yet" for "absent" waits for answeredChanged().
 *
 * The one owner of "is the peer on the bus?" (review 2026-12-14 second
 * round, R1-DS (D)): the clients asked it three ways, two of them blocking
 * the GUI thread for up to the bus's 25 s timeout (isServiceRegistered).
 */
class BusPresence : public QObject
{
    Q_OBJECT

public:
    explicit BusPresence(const QString &service, QObject *parent = nullptr);
    ~BusPresence() override;

    [[nodiscard]] QString service() const
    {
        return m_service;
    }
    /** Whether the bus has said, once, who owns the name (if anyone). */
    [[nodiscard]] bool answered() const
    {
        return m_answered;
    }
    /** Whether the name has an owner, as the bus last said; false before. */
    [[nodiscard]] bool present() const
    {
        return !m_owner.isEmpty();
    }
    /** The owner's unique connection name, or "". */
    [[nodiscard]] QString owner() const
    {
        return m_owner;
    }

Q_SIGNALS:
    /** The bus answered for the first time. */
    void answeredChanged();
    /** The name got a new owner, or lost it (@p owner ""). */
    void ownerChanged(const QString &owner);

private:
    void setOwner(const QString &newOwner);

    QString m_service;
    QString m_owner;
    bool m_answered = false;
    QDBusServiceWatcher m_watcher;
    std::unique_ptr<QDBusPendingCallWatcher> m_firstAnswer;
};
