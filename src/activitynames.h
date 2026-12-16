/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include <QObject>
#include <QVariantList>

#include <memory>
#include <vector>

namespace KActivities
{
class Consumer;
class Info;
}

/**
 * Every activity, running or stopped, as [{id, name}], for the favourites' "Show in
 * Favorites" submenu: built on first use, kept until the set changes or one
 * is renamed (the set's own signal misses a rename). Split out of
 * AppGridFavoritesModel, whose favourites it has nothing to do with (review
 * 2026-12-14, R2-DS (C)).
 */
class ActivityNames : public QObject
{
    Q_OBJECT

public:
    explicit ActivityNames(KActivities::Consumer *consumer, QObject *parent = nullptr);
    ~ActivityNames() override;

    [[nodiscard]] QVariantList list() const;

private:
    KActivities::Consumer *const m_consumer;
    mutable QVariantList m_list;
    mutable bool m_valid = false;
    // One Info per listed activity, kept so a rename drops the list.
    mutable std::vector<std::unique_ptr<KActivities::Info>> m_infos;
};
