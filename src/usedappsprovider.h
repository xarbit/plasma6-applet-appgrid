/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include <QObject>
#include <QSet>
#include <QString>
#include <QTimer>

namespace KActivities
{
namespace Stats
{
class ResultModel;
}
}

/**
 * Which applications have been used: what NewAppsTracker reads to clear the
 * "new app" badge (a recently installed app the user has never launched is
 * new; once launched it isn't). Filled by UsedAppsProvider from KActivities,
 * or directly by a test.
 */
class UsedApps : public QObject
{
    Q_OBJECT

public:
    using QObject::QObject;

    /** True once @p storageId has any recorded usage. */
    [[nodiscard]] bool isUsed(const QString &storageId) const
    {
        return m_used.contains(storageId);
    }

    /** Replace the used set; announces a change only when it differs. */
    void setUsed(QSet<QString> used);

Q_SIGNALS:
    void usedAppsChanged();

private:
    QSet<QString> m_used;
};

/**
 * Always-on KActivities view of which applications have been used (have any
 * usage score). AppGrid's own launch broadcasts
 * (ResourceInstance::notifyAccessed) feed the same database, so an app drops
 * out of "new" the moment it is launched.
 */
class UsedAppsProvider : public UsedApps
{
    Q_OBJECT

public:
    explicit UsedAppsProvider(QObject *parent = nullptr);
    ~UsedAppsProvider() override;

private:
    void rebuild();

    KActivities::Stats::ResultModel *m_model = nullptr;
    // One rebuild per burst of KActivities signals (a launch inserts a row,
    // a "Launch All" several), as FrecencyProvider does.
    QTimer *m_rebuildTimer = nullptr;
};
