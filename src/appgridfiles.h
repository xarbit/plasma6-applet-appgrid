/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include "iconname.h"

#include <QString>
#include <QStringList>
#include <QVariantMap>

/**
 * The two files every AppGrid process shares: one spelling, so a typo in one
 * place cannot split the shared state (review 2026-12-13, C11-DS).
 */
namespace AppGridFiles
{
/** The settings, hidden apps and folders: $XDG_CONFIG_HOME/appgridrc. */
inline QString config()
{
    return QStringLiteral("appgridrc");
}

/** What use leaves behind (recents, launch counts, the new-app baseline):
 *  $XDG_STATE_HOME/appgridstaterc. */
inline QString state()
{
    return QStringLiteral("appgridstaterc");
}

/** The settings that stay in each widget's own config (plasmashell's
 *  appletsrc), not in appgridrc: its panel button. */
inline QStringList buttonKeys()
{
    return {QStringLiteral("icon"), QStringLiteral("useCustomButtonImage"), QStringLiteral("customButtonImage"), QStringLiteral("menuLabel")};
}

/** The launch state's keys, shared by LaunchStateStore and the 1.9
 *  hand-over (review 2026-12-14, C3-MI): the hidden apps in appgridrc's
 *  [General], the recents in the state file's [General], one entry per app
 *  in its [LaunchCounts]; launchCounts was 1.9's "id=count" list. */
inline QString hiddenAppsKey()
{
    return QStringLiteral("hiddenApps");
}
inline QString recentAppsKey()
{
    return QStringLiteral("recentApps");
}
inline QString launchCountsGroup()
{
    return QStringLiteral("LaunchCounts");
}
inline QString legacyLaunchCountsKey()
{
    return QStringLiteral("launchCounts");
}

/** The widget's activation shortcut, edited with its panel button: Plasma
 *  keeps it as the applet's globalShortcut (portable text), not in its config. */
inline QString shortcutKey()
{
    return QStringLiteral("globalShortcut");
}

/** What the settings window edits of a widget: its button and its shortcut
 *  (the window gets it from here, not a list of its own: review 2026-12-14,
 *  D3-MI). */
inline QStringList widgetKeys()
{
    return buttonKeys() << shortcutKey();
}

/** Which variant the widget is ("panel" or "center"), reported with its
 *  button for the settings window; read-only, never accepted back. */
inline QString variantKey()
{
    return QStringLiteral("variant");
}

/** The widget's form factor (Plasma::Types::FormFactor), reported the same
 *  way: a vertical panel has no room for a text label. */
inline QString formFactorKey()
{
    return QStringLiteral("formFactor");
}

/** What of @p values may become a panel button: the button keys and the
 *  shortcut only, each of its type (a flag for useCustomButtonImage, text for
 *  the rest). The map comes over the session bus from any process of the
 *  user, and goes into plasmashell's config (review 2026-12-13, D14-DS). */
inline QVariantMap acceptedWidgetSettings(const QVariantMap &values)
{
    QVariantMap accepted;
    const QStringList keys = widgetKeys();
    for (auto it = values.cbegin(); it != values.cend(); ++it) {
        if (!keys.contains(it.key())) {
            continue;
        }
        const int wanted = it.key() == QLatin1String("useCustomButtonImage") ? QMetaType::Bool : QMetaType::QString;
        if (it.value().typeId() != wanted) {
            continue;
        }
        // The button's icon and image are shown by Kirigami.Icon, which
        // fetches a URL: a name or a local file only (review 2026-12-14, Z1-MI).
        const bool image = it.key() == QLatin1String("icon") || it.key() == QLatin1String("customButtonImage");
        if (image && IconName::safe(it.value().toString()) != it.value().toString()) {
            continue;
        }
        accepted.insert(it.key(), it.value());
    }
    return accepted;
}
}
