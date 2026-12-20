/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include <QSet>
#include <QString>
#include <QStringList>

/**
 * The apps the user hid, in the order hidden, with the set the filter and
 * sort hot paths look up. Held by LaunchStateStore.
 *
 * Plain value type, unit-testable on its own. Mutating methods return
 * whether it changed, so the store knows whether to save and signal.
 */
class HiddenApps
{
public:
    [[nodiscard]] const QStringList &list() const
    {
        return m_hidden;
    }
    bool set(const QStringList &next);
    bool hide(const QString &sid); // append if new; false if empty/duplicate
    bool unhide(const QString &sid);
    [[nodiscard]] bool isHidden(const QString &sid) const
    {
        return !sid.isEmpty() && m_hiddenSet.contains(sid);
    }

private:
    QStringList m_hidden;
    // Kept in step with m_hidden on every write.
    QSet<QString> m_hiddenSet;
};
