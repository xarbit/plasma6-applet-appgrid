/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include <KConfigSkeleton>
#include <QVariantList>

/**
 * The base of the generated AppGridConfig (Inherits= in its .kcfgc): the
 * settings main.xml cannot describe.
 *
 * customHeaderActions (#196), the user's own header actions, is a list of
 * records. KConfigXT has no type for that, so it is an item of its own that
 * stores each action as a group, the way Kate stores its external tools:
 *
 *   [General]
 *   customHeaderActions=custom-1,custom-2      (the order)
 *   [CustomHeaderActions][custom-1]
 *   Label=Restart Plasma
 *   Icon=view-refresh
 *   Command=plasmashell --replace
 *   RunInTerminal=false
 *   Placement=menu
 *
 * It is an item like any other: the settings window buffers, compares,
 * applies and resets it with the rest. QML sees a list of maps with the
 * fields id, label, icon, command, runInTerminal and placement.
 */
class AppGridConfigBase : public KConfigSkeleton
{
    Q_OBJECT
    Q_PROPERTY(QVariantList customHeaderActions READ customHeaderActions WRITE setCustomHeaderActions NOTIFY customHeaderActionsChanged)

public:
    explicit AppGridConfigBase(const QString &configName, QObject *parent = nullptr);

    [[nodiscard]] QVariantList customHeaderActions() const
    {
        return m_customHeaderActions;
    }
    void setCustomHeaderActions(const QVariantList &actions);

    /** A 2.0 pre-release stored each action as a JSON string in the list:
     *  turn those into groups. A no-op once done. */
    static void migrateCustomHeaderActions(KConfig &config);

Q_SIGNALS:
    void customHeaderActionsChanged();

private:
    QVariantList m_customHeaderActions;
};
