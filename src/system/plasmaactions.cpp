/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "system/plasmaactions.h"

#include "system/applauncher.h"
#include "system/sessionactions.h"

#include <KIO/CommandLauncherJob>

SessionControl::SessionControl(QObject *parent)
    : QObject(parent)
{
    // Whatever becomes possible or not - a session starting, logind's answer
    // arriving - the availability is read again.
    for (const auto signal : {&SessionManagement::canSuspendChanged,
                              &SessionManagement::canHibernateChanged,
                              &SessionManagement::canRebootChanged,
                              &SessionManagement::canShutdownChanged,
                              &SessionManagement::canLockChanged,
                              &SessionManagement::canLogoutChanged,
                              &SessionManagement::canSwitchUserChanged}) {
        connect(&m_session, signal, this, &SessionControl::availabilityChanged);
    }
}

QStringList SessionControl::actionIds()
{
    QStringList ids;
    for (const auto &action : AppGrid::sessionActions<SessionManagement>()) {
        ids.append(action.id);
    }
    return ids;
}

QVariantMap SessionControl::availability() const
{
    QVariantMap out;
    for (const auto &action : AppGrid::sessionActions<SessionManagement>()) {
        out.insert(action.id, (m_session.*action.can)());
    }
    return out;
}

bool SessionControl::run(const QString &id)
{
    for (const auto &action : AppGrid::sessionActions<SessionManagement>()) {
        if (id == action.id) {
            action.run(m_session);
            return true;
        }
    }
    return false;
}

QStringList MenuEditor::arguments(const QString &item)
{
    return item.isEmpty() ? QStringList() : QStringList{item};
}

void MenuEditor::open(const QString &item) const
{
    auto *job = new KIO::CommandLauncherJob(QStringLiteral("kmenuedit"), arguments(item));
    job->setDesktopName(QStringLiteral("org.kde.kmenuedit"));
    AppLauncher::start(job);
}
