/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

class KConfig;
class KConfigGroup;

/**
 * The one-shot move of what a 1.9 applet kept in its own config to where it
 * lives in 2.0.
 */
namespace AppletMigration
{
/** Move the applet's [Configuration][General] (@p appletGeneral) out, the
 *  first time any applet runs 2.0: its settings into @p appgridrc, its hidden
 *  apps there too, its recents and launch counts into @p state (the state
 *  file, the counts as its [LaunchCounts] group). A launch list another launcher already holds is kept. Flagged in
 *  @p appgridrc, so it runs once: a list the user empties later is never
 *  seeded again. Written with Notify, so a running launcher picks it up. */
void copySettingsToStandalone(const KConfigGroup &appletGeneral, KConfig &appgridrc, KConfig &state);
}
