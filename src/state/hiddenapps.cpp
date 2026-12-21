/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "state/hiddenapps.h"

#include <utility>

bool HiddenApps::set(const QStringList &next)
{
    // Each once: of an app listed twice (a hand edit) unhide() took one, and
    // the other hid it again after a restart (review 2026-12-21, C3).
    QStringList unique = next;
    unique.removeDuplicates();
    if (m_hidden == unique) {
        return false;
    }
    m_hidden = std::move(unique);
    m_hiddenSet = QSet<QString>(m_hidden.cbegin(), m_hidden.cend());
    return true;
}

bool HiddenApps::hide(const QString &sid)
{
    if (sid.isEmpty() || m_hiddenSet.contains(sid)) {
        return false;
    }
    m_hidden.append(sid);
    m_hiddenSet.insert(sid);
    return true;
}

bool HiddenApps::unhide(const QString &sid)
{
    if (!m_hiddenSet.remove(sid)) {
        return false;
    }
    m_hidden.removeOne(sid); // the set keeps m_hidden unique, so one is enough
    return true;
}
