/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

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

/** What use leaves behind (the new-app baseline, the hints learnt):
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
 *  [General]. The others are what older versions kept of their own
 *  launches, now KActivities' (#242), and only ever deleted: the recents,
 *  the [LaunchCounts] group, and 1.9's "id=count" launchCounts list. */
inline QString hiddenAppsKey()
{
    return QStringLiteral("hiddenApps");
}
/** 1.7's favourites, kept in the widget's config before 1.8 put them in
 *  KActivities (with favoritesPortedToKAstats), and the [Migration] entry
 *  that hands them on in 2.0. */
inline QString oldFavoritesKey()
{
    return QStringLiteral("favoriteApps");
}
inline QString oldFavoritesPortedKey()
{
    return QStringLiteral("favoritesPortedToKAstats");
}
inline QString legacyFavoritesKey()
{
    return QStringLiteral("FavoritesOf17");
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
}
