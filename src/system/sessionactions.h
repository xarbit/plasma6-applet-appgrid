/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include <QLatin1String>

#include <array>

namespace AppGrid
{
/**
 * One row per session action: its header id, whether it can run, how it
 * runs. A template over the session so a test can tell which call each id
 * reads and runs - SessionManagement answers the same on a usual system, so
 * a mix-up would pass unseen there (review 2026-12-27, D3-DS).
 */
template<typename Session>
struct SessionAction {
    QLatin1String id;
    bool (Session::*can)() const = nullptr;
    void (*run)(Session &) = nullptr;
};

template<typename Session>
const std::array<SessionAction<Session>, 7> &sessionActions()
{
    static const std::array<SessionAction<Session>, 7> actions{{
        {QLatin1String("sleep"),
         &Session::canSuspend,
         [](Session &s) {
             s.suspend();
         }},
        {QLatin1String("hibernate"),
         &Session::canHibernate,
         [](Session &s) {
             s.hibernate();
         }},
        {QLatin1String("restart"),
         &Session::canReboot,
         [](Session &s) {
             s.requestReboot();
         }},
        {QLatin1String("shutdown"),
         &Session::canShutdown,
         [](Session &s) {
             s.requestShutdown();
         }},
        {QLatin1String("lock"),
         &Session::canLock,
         [](Session &s) {
             s.lock();
         }},
        {QLatin1String("logout"),
         &Session::canLogout,
         [](Session &s) {
             s.requestLogout();
         }},
        {QLatin1String("switchuser"),
         &Session::canSwitchUser,
         [](Session &s) {
             s.switchUser();
         }},
    }};
    return actions;
}
}
