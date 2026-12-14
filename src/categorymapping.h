/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include <QHash>
#include <QString>

/**
 * Maps a freedesktop .desktop Categories token to one of the
 * AppGrid display buckets (Utilities, Development, Graphics,
 * Internet, Multimedia, Office, Games, Education, System).
 * Returns an empty string when the token is not mapped.
 *
 * The lookup table is built once on first call.
 */
[[nodiscard]] QString mapCategoryToken(const QString &token);

/**
 * Direct read access to the lookup table for unit tests.
 * Returns a reference to the static map.
 */
[[nodiscard]] const QHash<QString, QString> &categoryMap();

/**
 * The AppGrid display buckets - the English tokens categoryMap() produces
 * plus the "Other" fallback - in one table with their label and icon, so a
 * new bucket is one line. In table order.
 */
[[nodiscard]] QStringList bucketNames();

/** The translated label of @p bucket (the English token); @p bucket itself
 *  when it is not a bucket. */
[[nodiscard]] QString bucketLabel(const QString &bucket);

/**
 * The freedesktop menu-category icon of @p bucket (e.g. "Games" ->
 * "applications-games-symbolic"); the "Other" icon for an unknown bucket.
 * Keyed on the untranslated bucket so the lookup is locale-independent.
 * System-categories mode uses the menu group's own .directory icon instead
 * (KServiceGroup::icon()).
 */
[[nodiscard]] QString bucketIcon(const QString &bucket);
