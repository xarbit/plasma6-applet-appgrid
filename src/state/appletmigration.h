/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include <KConfigGroup>
#include <QList>
#include <QString>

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
 *  @p widgets: every AppGrid widget of the shell, by plugin id. 1.9 kept
 *  the hidden apps per widget: all of theirs are taken in. The settings are
 *  one set, the first widget's that has any (a widget just put in place of a
 *  1.9 one has none, only its button), in this order: a 1.9 launcher widget
 *  (kept as a placeholder under its old id: it is the one being replaced),
 *  then the centred launcher's, then the popups'; the widget that runs this
 *  first among its kind. Two with settings of their own, the launcher's are
 *  the ones (owner, 2026-12-23): the popup, which loads first, won. */
struct Widget {
    QString pluginId;
    KConfigGroup general;
    bool own = false; // the widget that runs this
};
void copySettingsToStandalone(const QList<Widget> &widgets, KConfig &appgridrc);
/** @p widgets in the order their settings count (above). */
[[nodiscard]] QList<KConfigGroup> bySettingsOrder(const QList<Widget> &widgets);
}
