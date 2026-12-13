/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include "appidsmodel.h"
#include "launchstatestore.h"
#include <QtQmlIntegration/qqmlintegration.h>

#include <QPointer>

/**
 * The recently launched apps, most recent first, for the recents row: one row
 * per app with its fields, following the launch state store live. A QML type
 * each recents row creates, given the controller's store.
 */
class RecentAppsModel : public AppIdsModel
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(LaunchStateStore *launchState READ launchState WRITE setLaunchState NOTIFY launchStateChanged)
    // At most this many rows, most recent first; 0 shows every recent launch
    // the store keeps. What the row shows - the store's history is not cut.
    Q_PROPERTY(int limit READ limit WRITE setLimit NOTIFY limitChanged)

public:
    explicit RecentAppsModel(QObject *parent = nullptr);

    [[nodiscard]] LaunchStateStore *launchState() const
    {
        return m_state.data();
    }
    void setLaunchState(LaunchStateStore *state);

    [[nodiscard]] int limit() const
    {
        return m_limit;
    }
    void setLimit(int rows);

Q_SIGNALS:
    void launchStateChanged();
    void limitChanged();

protected:
    void appsChanged() override;

private:
    /** The store's recents without apps that do not resolve or are hidden. */
    void refresh();

    QPointer<LaunchStateStore> m_state;
    int m_limit = 0;
};
