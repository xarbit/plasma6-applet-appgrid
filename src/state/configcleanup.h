/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

class KConfigGroup;

namespace ConfigCleanup
{
/** One-time tidy of @p group: drop keys older versions wrote that no current
 *  code reads — 1.x→2.0 migration flags and appearance settings removed in the
 *  2.0 window rework — and carry a replaced setting over to its new key
 *  (openOnActiveScreen → openOnScreen, #236; startWithFavorites →
 *  startTab, #222). For appgridrc [General] only - never the applet's
 *  config(), which is plasmashell's appletsrc: writing and syncing that from
 *  the applet's constructor resets panel settings (see AppGridPlugin's
 *  constructor). Idempotent; syncs only when something changed. */
void pruneObsoleteKeys(KConfigGroup &group);

/** The same tidy for a migrated 1.9 widget's [Configuration][General]
 *  (@p widget): the keys no current code reads go, its settings, hidden
 *  apps, panel button and 1.7 favourites stay, for a migration run again,
 *  and 1.9's own migration flags, for a return to 1.9.
 *  Never syncs: the group is in plasmashell's appletsrc, and the applet
 *  saves it as Plasma does (AppGridPlugin::migrateConfigToStandalone). */
void pruneMigratedWidget(KConfigGroup &widget);
}
