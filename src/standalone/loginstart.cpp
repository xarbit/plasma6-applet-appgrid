/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "standalone/loginstart.h"

#include "appgridconfig.h"
#include "system/systemactions.h"

#include <KConfig>
#include <KConfigGroup>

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

bool wanted()
{
    const AppGridConfig settings;
    const int mode = settings.daemonAtLogin();
    const KConfig appletsrc(AppGrid::ShellLayout::AppletsConfig.toString(), KConfig::SimpleConfig);
    return wanted(mode, appletsrc);
}
}
