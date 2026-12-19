/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include <KConfigGroup>
#include <QList>

class KConfig;

/**
 * The one-shot move of what a 1.9 applet kept in its own config to where it
 * lives in 2.0.
 */
namespace AppletMigration
{
/** Move the applet's [Configuration][General] (@p appletGeneral) out, the
 *  first time any applet runs 2.0: its settings into @p appgridrc, its hidden
 *  apps there too. A list the 2.0 daemon already holds is kept, the 1.9 one
 *  joined after it. Flagged in @p appgridrc, so it runs once: a list the user
 *  empties later is never seeded again. Written with Notify, so a running
 *  launcher picks it up. 1.9's recents and launch counts are not taken:
 *  KActivities has those launches, and is the record now (#242).
 *
 *  1.9 kept the hidden apps per widget: @p otherApplets, the other AppGrid
 *  widgets' [General], are taken in at the same time - their hidden apps
 *  added. Their settings are not: one set of settings, this widget's - or,
 *  when it has none (a widget just put in place of a 1.9 one), the first of
 *  @p otherApplets that has. */
void copySettingsToStandalone(const KConfigGroup &appletGeneral, KConfig &appgridrc, const QList<KConfigGroup> &otherApplets = {});
}
