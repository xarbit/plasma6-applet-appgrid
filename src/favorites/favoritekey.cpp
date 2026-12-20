/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "favorites/favoritekey.h"

#include "apps/appurl.h"

#include <utility>

QString FavoriteKey::stored() const
{
    return m_key.isEmpty() ? QString() : AppUrl::toFavoriteId(m_key);
}

FavoriteKeys::FavoriteKeys(FavoriteId::MenuIdResolver menuIdResolver)
    : m_menuIdOf(std::move(menuIdResolver))
{
    if (!m_menuIdOf) {
        m_menuIdOf = [](const QString &) {
            return QString();
        };
    }
}

FavoriteKey FavoriteKeys::of(const QString &anySpelling) const
{
    return FavoriteKey(AppUrl::stripScheme(FavoriteId::normalized(anySpelling, m_menuIdOf)));
}
