/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "standalone/loginstart.h"

#include "appgridconfig.h"
#include "system/systemactions.h"

#include "appgrid_debug.h"

#include <KConfig>
#include <KConfigGroup>
#include <KDirWatch>

#include <QStandardPaths>
#include <QWindow>

namespace
{
// Before 2.0 the launcher widget had the app's id (package/updates).
bool isLauncher(const QString &plugin)
{
    return plugin == QLatin1String("dev.xarbit.appgrid.launcher") || plugin == QLatin1String("dev.xarbit.appgrid");
}

// Containments][N][Applets][M]: each widget's plugin, in any containment.
bool anyLauncher(const KConfigGroup &group)
{
    if (isLauncher(group.readEntry(AppGrid::ShellLayout::PluginKey.toString(), QString()))) {
        return true;
    }
    const QStringList children = group.groupList();
    for (const QString &child : children) {
        if (anyLauncher(group.group(child))) {
            return true;
        }
    }
    return false;
}
}

namespace LoginStart
{
bool launcherWidgetSetUp(const KConfig &appletsrc)
{
    const KConfigGroup containments = appletsrc.group(AppGrid::ShellLayout::ContainmentsGroup.toString());
    const QStringList ids = containments.groupList();
    for (const QString &id : ids) {
        const KConfigGroup applets = containments.group(id).group(QStringLiteral("Applets"));
        const QStringList widgets = applets.groupList();
        for (const QString &widget : widgets) {
            if (anyLauncher(applets.group(widget))) {
                return true;
            }
        }
    }
    return false;
}

bool wanted(int mode, const KConfig &appletsrc)
{
    switch (mode) {
    case Always:
        return true;
    case Never:
        return false;
    default:
        return launcherWidgetSetUp(appletsrc);
    }
}

bool mayStay(int mode, const KConfig &appletsrc)
{
    return mode != WithLauncherWidget || launcherWidgetSetUp(appletsrc);
}

bool wanted()
{
    const AppGridConfig settings;
    const int mode = settings.daemonAtLogin();
    const KConfig appletsrc(AppGrid::ShellLayout::AppletsConfig.toString(), KConfig::SimpleConfig);
    return wanted(mode, appletsrc);
}
}

namespace
{
KConfig plasmaLayout()
{
    return KConfig(AppGrid::ShellLayout::AppletsConfig.toString(), KConfig::SimpleConfig);
}
}

LoginStartWatch::LoginStartWatch(QWindow *window, std::function<void()> leave)
    : QObject(window)
    , m_window(window)
    , m_leave(std::move(leave))
    , m_hadLauncher(LoginStart::launcherWidgetSetUp(plasmaLayout()))
{
    constexpr int kSettleMs = 60 * 1000;
    m_settle.setSingleShot(true);
    m_settle.setInterval(kSettleMs);
    connect(&m_settle, &QTimer::timeout, this, &LoginStartWatch::check);
    // Shown when it was due: it looks again once hidden.
    connect(window, &QWindow::visibleChanged, this, [this](bool visible) {
        if (!visible && m_leavePending) {
            m_settle.start();
        }
    });
    const QString layout = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + u'/' + AppGrid::ShellLayout::AppletsConfig;
    auto *watch = new KDirWatch(this);
    watch->addFile(layout);
    connect(watch, &KDirWatch::dirty, &m_settle, qOverload<>(&QTimer::start));
    connect(watch, &KDirWatch::created, &m_settle, qOverload<>(&QTimer::start));
    connect(watch, &KDirWatch::deleted, &m_settle, qOverload<>(&QTimer::start));
}

void LoginStartWatch::setDelay(int ms)
{
    m_settle.setInterval(ms);
}

void LoginStartWatch::check()
{
    m_leavePending = false;
    const KConfig appletsrc = plasmaLayout();
    if (LoginStart::launcherWidgetSetUp(appletsrc)) {
        m_hadLauncher = true;
        return;
    }
    const AppGridConfig settings;
    if (!m_hadLauncher || LoginStart::mayStay(settings.daemonAtLogin(), appletsrc)) {
        return;
    }
    if (m_window->isVisible()) {
        m_leavePending = true;
        return;
    }
    qCInfo(APPGRID) << "the last Launcher widget went: the daemon leaves (Ready at login)";
    m_leave();
}
