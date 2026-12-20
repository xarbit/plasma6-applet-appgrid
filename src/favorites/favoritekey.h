/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include "favorites/favoriteid.h"

#include <QHashFunctions>
#include <QString>

#include <utility>

/**
 * @brief One favourite's identity, whatever spelling it came in (#243).
 *
 * The form KActivities stores it under (FavoriteId::normalized), without
 * the "applications:" scheme: "org.kde.kate.desktop",
 * "org.kde.kate.desktop?action=new", "/home/u/a.txt",
 * "preferred://browser", "https://kde.org/". Only FavoriteKeys makes one,
 * so a string in another spelling cannot pass for a key: a document
 * dropped as "file:///…" and listed by KActivities as its path, or an app
 * by its file name and by its menu id, are one key - they were two, and the
 * favourite showed outside its folder.
 */
class FavoriteKey
{
public:
    /** No favourite. */
    FavoriteKey() = default;

    /** The key, as the folder layout keeps it. */
    [[nodiscard]] const QString &toString() const
    {
        return m_key;
    }
    /** As KActivities stores it: the key with the scheme for an app. */
    [[nodiscard]] QString stored() const;
    [[nodiscard]] bool isEmpty() const
    {
        return m_key.isEmpty();
    }
    /** A file or other URL, not an app or a role (FavoriteId::isDocument). */
    [[nodiscard]] bool isDocument() const
    {
        return FavoriteId::isDocument(m_key);
    }

    friend bool operator==(const FavoriteKey &, const FavoriteKey &) = default;
    friend size_t qHash(const FavoriteKey &key, size_t seed = 0) noexcept
    {
        return qHash(key.m_key, seed);
    }

private:
    friend class FavoriteKeys;
    explicit FavoriteKey(QString key)
        : m_key(std::move(key))
    {
    }
    QString m_key;
};

/**
 * @brief Makes FavoriteKeys: the one rule, with the menu's ids.
 *
 * Without a resolver, documents are still one key and the scheme goes;
 * apps are taken by the id they came with.
 */
class FavoriteKeys
{
public:
    explicit FavoriteKeys(FavoriteId::MenuIdResolver menuIdResolver = {});

    /** The key of the favourite @p anySpelling names; empty for none. A key
     *  made from a key (toString() or stored()) is that key. */
    [[nodiscard]] FavoriteKey of(const QString &anySpelling) const;

private:
    FavoriteId::MenuIdResolver m_menuIdOf;
};
