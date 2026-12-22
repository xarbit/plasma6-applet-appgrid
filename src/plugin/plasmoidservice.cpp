/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "plugin/plasmoidservice.h"
#include "common/appgridfiles.h"
#include "state/widgetsettings.h"

#include "apps/appurl.h"
#include "plugin/appgridplugin.h"

#include <QKeySequence>

AppGridPlasmoidService::AppGridPlasmoidService(AppGridPlugin *plugin, QObject *parent)
    : QObject(parent)
    , m_plugin(plugin)
{
}

void AppGridPlasmoidService::requestAddToTaskManager(const QString &desktopFile)
{
    // Any process of the user can call this, and the string goes on to the
    // task manager's launcher list: take only what the daemon sends, a
    // .desktop file by absolute path (by its shape: a stat() could hang
    // plasmashell on a dead mount, see AppUrl::isDesktopFile).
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
    if (!m_plugin) {
        return {};
    }
    QVariantMap appearance = m_plugin->buttonAppearance();
    appearance.insert(AppGridFiles::shortcutKey(), m_plugin->globalShortcut().toString(QKeySequence::PortableText));
    appearance.insert(AppGridFiles::variantKey(), m_plugin->isPanelVariant() ? QStringLiteral("panel") : QStringLiteral("center"));
    appearance.insert(AppGridFiles::formFactorKey(), static_cast<int>(m_plugin->formFactor()));
    return appearance;
}

void AppGridPlasmoidService::setButtonAppearance(const QVariantMap &values)
{
    // Like requestAddToTaskManager(): any process of the user can call this,
    // and the map is written to plasmashell's config - take only the button.
    const WidgetSettings accepted = WidgetSettings::fromBus(values);
    if (!accepted.isEmpty()) {
        Q_EMIT setWidgetSettingsRequested(accepted);
    }
}
