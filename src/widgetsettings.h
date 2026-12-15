/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include <QString>
#include <QVariantMap>

#include <optional>

/**
 * What the settings window edits of a widget - its panel button and its
 * activation shortcut - as one typed value, each field set or not (a change
 * may carry some of them). The one place that knows each key's type and
 * rule; the bus carries it as a{sv} (review 2026-12-14 second round,
 * R2-DS (Z): the types lived in a key-by-key filter and in a guess from the
 * config item's type).
 */
struct WidgetSettings {
    std::optional<QString> icon;
    std::optional<bool> useCustomButtonImage;
    std::optional<QString> customButtonImage;
    std::optional<QString> menuLabel;
    /** Portable text ("Meta+Alt+A"), as Plasma keeps the applet's shortcut. */
    std::optional<QString> shortcut;

    /** What of @p values may become a widget's settings: these keys only,
     *  each of its type (a flag for useCustomButtonImage, text for the rest),
     *  and for the icon and image a name or a local file - Kirigami.Icon
     *  fetches a URL (review 2026-12-14, Z1-MI). The map comes over the
     *  session bus from any process of the user and goes into plasmashell's
     *  config (review 2026-12-13, D14-DS). */
    [[nodiscard]] static WidgetSettings fromBus(const QVariantMap &values);
    /** The set fields, under their keys (AppGridFiles::widgetKeys()). */
    [[nodiscard]] QVariantMap toBus() const;
    [[nodiscard]] bool isEmpty() const
    {
        return toBus().isEmpty();
    }
};
