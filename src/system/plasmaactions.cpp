/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "system/plasmaactions.h"

#include "system/applauncher.h"

#include <KIO/CommandLauncherJob>

#include <array>

namespace
{
// One row per session action: its header id, whether it can run, how it runs.
struct SessionAction {
    QLatin1String id;
    bool (SessionManagement::*can)() const = nullptr;
    void (*run)(SessionManagement &) = nullptr;
};

const std::array<SessionAction, 7> kSessionActions{{
    {QLatin1String("sleep"),
     &SessionManagement::canSuspend,
     [](SessionManagement &s) {
         s.suspend();
     }},
    {QLatin1String("hibernate"),
     &SessionManagement::canHibernate,
     [](SessionManagement &s) {
         s.hibernate();
     }},
    {QLatin1String("restart"),
     &SessionManagement::canReboot,
     [](SessionManagement &s) {
         s.requestReboot();
     }},
    {QLatin1String("shutdown"),
     &SessionManagement::canShutdown,
     [](SessionManagement &s) {
         s.requestShutdown();
     }},
    {QLatin1String("lock"),
     &SessionManagement::canLock,
     [](SessionManagement &s) {
         s.lock();
     }},
    {QLatin1String("logout"),
     &SessionManagement::canLogout,
     [](SessionManagement &s) {
         s.requestLogout();
     }},
    {QLatin1String("switchuser"),
     &SessionManagement::canSwitchUser,
     [](SessionManagement &s) {
         s.switchUser();
     }},
}};
}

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
    for (const SessionAction &action : kSessionActions) {
        ids.append(action.id);
    }
    return ids;
}

QVariantMap SessionControl::availability() const
{
    QVariantMap out;
    for (const SessionAction &action : kSessionActions) {
        out.insert(action.id, (m_session.*action.can)());
    }
    return out;
}

bool SessionControl::run(const QString &id)
{
    for (const SessionAction &action : kSessionActions) {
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
