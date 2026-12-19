/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include <QAbstractItemModel>
#include <QObject>
#include <QStringList>

#include "frecencyscoring.h"

class QTimer;

namespace KActivities
{
namespace Stats
{
class Query;
class ResultModel;
}
}

/**
 * A live KActivities Stats query, read as its resources in the model's order.
 * The scaffolding the usage readers shared, each with its own copy: the
 * ResultModel, its four change signals, one rebuild per burst of them
 * (a launch moves, inserts and changes rows at once), and the walk over the
 * rows (review 2026-12-14 second round, B8-DS: the copies had drifted - one
 * missed dataChanged). What the resources mean is the reader's
 * (FrecencyScoring::scoresFromResources(), usedFromResources()).
 */
class KAStatsResources : public QObject
{
    Q_OBJECT

public:
    explicit KAStatsResources(QObject *parent = nullptr);
    ~KAStatsResources() override;

    /** Run @p query, replacing any running one; changed() follows. */
    void start(const KActivities::Stats::Query &query);
    /** Load every row of @p model, a KAStats ResultModel: it loads a batch
     *  (50) at a time and the rest on fetchMore(), which only a view calls
     *  - without, a reader of its rows sees 50 (#243). Bounded by the
     *  query's limit. */
    static void fetchAll(QAbstractItemModel *model);
    /** Stop the query; the resources empty (changed() if they were not). */
    void stop();
    [[nodiscard]] bool isRunning() const
    {
        return m_model != nullptr;
    }
    /** Forget the use of @p gone, in the query's activities and agents. */
    void forget(const QStringList &gone);
    /** Forget the use of every resource the query matches. */
    void forgetAll();

    /** The query's resources, in its order: best-first for a scored one. */
    [[nodiscard]] QStringList resources() const
    {
        return m_resources;
    }
    /** The same rows with their stored scores and update times. */
    [[nodiscard]] const QList<FrecencyScoring::Use> &uses() const
    {
        return m_uses;
    }

Q_SIGNALS:
    void changed();

private:
    void reread();

    KActivities::Stats::ResultModel *m_model = nullptr;
    QTimer *m_rereadTimer = nullptr;
    QStringList m_resources;
    QList<FrecencyScoring::Use> m_uses;
};
