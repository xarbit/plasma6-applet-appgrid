/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include <QHash>
#include <QObject>
#include <QString>

namespace KActivities
{
namespace Stats
{
class ResultModel;
}
}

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
class QTimer;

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
    void rebuildScores();
    void teardownModel();

    bool m_enabled = false;
    KActivities::Stats::ResultModel *m_model = nullptr;
    // A burst of model signals (one launch moves, inserts and changes rows)
    // rebuilds once (review 2026-12-13, B4-MI).
    QTimer *m_rebuildTimer = nullptr;
    QHash<QString, int> m_scores;
};
