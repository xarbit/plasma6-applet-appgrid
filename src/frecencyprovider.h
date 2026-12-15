/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include "kastatsresources.h"

#include <QHash>
#include <QObject>
#include <QString>

/**
 * Pulls a frecency-ranked (frequency + recency) list of recently-launched apps
 * from KActivities and exposes it as a storageId → integer rank map. Higher
 * map value = better rank (top of the KAStats list = the largest score).
 *
 * Idle until setEnabled(true) - no KAStats traffic, an empty map - which
 * follows searchUsesFrecency (on by default): a user who turns the bias off
 * pays nothing for it.
 * Read-only with respect to KActivities; AppGrid's launch broadcasts already
 * feed the database (see #95 close-out / LaunchService::launch).
 */

class FrecencyProvider : public QObject
{
    Q_OBJECT

public:
    explicit FrecencyProvider(QObject *parent = nullptr);
    ~FrecencyProvider() override;

    [[nodiscard]] bool isEnabled() const
    {
        return m_enabled;
    }
    void setEnabled(bool enabled);

    [[nodiscard]] QHash<QString, int> scores() const
    {
        return m_scores;
    }

Q_SIGNALS:
    void scoresChanged();

private:
    void rescore();

    bool m_enabled = false;
    KAStatsResources m_usage;
    QHash<QString, int> m_scores;
};
