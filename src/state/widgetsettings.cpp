/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "state/widgetsettings.h"

#include "common/appgridfiles.h"
#include "common/iconname.h"

namespace
{
const QString kIcon = QStringLiteral("icon");
const QString kUseCustomButtonImage = QStringLiteral("useCustomButtonImage");
const QString kCustomButtonImage = QStringLiteral("customButtonImage");
const QString kMenuLabel = QStringLiteral("menuLabel");

std::optional<QString> text(const QVariantMap &values, const QString &key)
{
    const auto it = values.constFind(key);
    if (it == values.cend() || it->typeId() != QMetaType::QString) {
        return std::nullopt;
    }
    return it->toString();
}

// A name or a local file, never a URL Kirigami.Icon would fetch.
std::optional<QString> image(const QVariantMap &values, const QString &key)
{
    const std::optional<QString> value = text(values, key);
    return value && IconName::safe(*value) == *value ? value : std::nullopt;
}
}

WidgetSettings WidgetSettings::fromBus(const QVariantMap &values)
{
    WidgetSettings settings;
    settings.icon = image(values, kIcon);
    if (const auto flag = values.constFind(kUseCustomButtonImage); flag != values.cend() && flag->typeId() == QMetaType::Bool) {
        settings.useCustomButtonImage = flag->toBool();
    }
    settings.customButtonImage = image(values, kCustomButtonImage);
    settings.menuLabel = text(values, kMenuLabel);
    settings.shortcut = text(values, AppGridFiles::shortcutKey());
    return settings;
}

QVariantMap WidgetSettings::toBus() const
{
    QVariantMap values;
    if (icon) {
        values.insert(kIcon, *icon);
    }
    if (useCustomButtonImage) {
        values.insert(kUseCustomButtonImage, *useCustomButtonImage);
    }
    if (customButtonImage) {
        values.insert(kCustomButtonImage, *customButtonImage);
    }
    if (menuLabel) {
        values.insert(kMenuLabel, *menuLabel);
    }
    if (shortcut) {
        values.insert(AppGridFiles::shortcutKey(), *shortcut);
    }
    return values;
}
