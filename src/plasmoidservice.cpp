/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "plasmoidservice.h"
#include "appgridfiles.h"

#include "appgridplugin.h"
#include "appurl.h"

AppGridPlasmoidService::AppGridPlasmoidService(AppGridPlugin *plugin, QObject *parent)
    : QObject(parent)
    , m_plugin(plugin)
{
}

void AppGridPlasmoidService::requestAddToTaskManager(const QString &desktopFile)
{
    // Any process of the user can call this, and the string goes on to the
    // task manager's launcher list: take only what the daemon sends, an
    // existing .desktop file by absolute path.
    if (!AppUrl::isDesktopFile(desktopFile)) {
        return;
    }
    Q_EMIT addToTaskManagerRequested(desktopFile);
}

QString AppGridPlasmoidService::panelScreenName() const
{
    return m_plugin ? m_plugin->panelScreenName() : QString();
}

QVariantMap AppGridPlasmoidService::buttonAppearance() const
{
    return m_plugin ? m_plugin->buttonAppearance() : QVariantMap();
}

void AppGridPlasmoidService::setButtonAppearance(const QVariantMap &values)
{
    // Like requestAddToTaskManager(): any process of the user can call this,
    // and the map is written to plasmashell's config - take only the button.
    const QVariantMap accepted = AppGridFiles::acceptedButtonAppearance(values);
    if (!accepted.isEmpty()) {
        Q_EMIT setButtonAppearanceRequested(accepted);
    }
}
