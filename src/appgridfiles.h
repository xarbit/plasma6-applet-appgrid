/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include <QString>
#include <QStringList>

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
}
