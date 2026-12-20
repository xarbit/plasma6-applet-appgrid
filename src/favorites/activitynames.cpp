/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "favorites/activitynames.h"

#include <PlasmaActivities/Consumer>
#include <PlasmaActivities/Info>

ActivityNames::ActivityNames(KActivities::Consumer *consumer, QObject *parent)
    : QObject(parent)
    , m_consumer(consumer)
{
    connect(m_consumer, &KActivities::Consumer::activitiesChanged, this, [this] {
        m_valid = false;
    });
}

ActivityNames::~ActivityNames() = default;

QVariantList ActivityNames::list() const
{
    if (m_valid) {
        return m_list;
    }
    m_list.clear();
    m_infos.clear();
    const QStringList ids = m_consumer->activities();
    m_list.reserve(ids.size());
    for (const QString &id : ids) {
        auto info = std::make_unique<KActivities::Info>(id);
        connect(info.get(), &KActivities::Info::nameChanged, this, [this] {
            m_valid = false;
        });
        m_list.append(QVariantMap{{QStringLiteral("id"), id}, {QStringLiteral("name"), info->name()}});
        m_infos.push_back(std::move(info));
    }
    m_valid = true;
    return m_list;
}
