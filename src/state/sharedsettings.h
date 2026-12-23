/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include <QObject>
#include <QVariantMap>

#include <functional>

class AppGridConfig;
class KCoreConfigSkeleton;

/**
 * The launcher's settings as every AppGrid front end shares them:
 * appgridrc, read through the generated AppGridConfig. The settings window,
 * a process of its own, edits them; the daemon and the panel applet in
 * plasmashell read them here and follow every save, so both launchers look
 * the same (Z2). A save from another process reloads the values, and
 * AppGridConfig announces each one that changed.
 */
class SharedSettings : public QObject
{
    Q_OBJECT

public:
    explicit SharedSettings(QObject *parent = nullptr);
    ~SharedSettings() override;

    [[nodiscard]] AppGridConfig *config() const
    {
        return m_settings;
    }

    /** Read the file again (after another process or a migration wrote it). */
    void reload();

    /** Keep @p config in step with its file: whenever another process writes
     *  it, read it again - unless @p mayReload, if given, says not now (the
     *  daemon: a save of its own is pending, and its change wins). The
     *  watch lives as long as @p owner. The panel's settings follow the
     *  daemon's this way, and the daemon follows the settings window, a
     *  migration or a hand edit (review 2026-12-13, D2-MI).
     *  Each save of @p config says so as KDE's settings do (KConfig's change
     *  notification), and one heard is read at once (KConfigWatcher); a
     *  write that says nothing - a hand edit - through the file's watch,
     *  which tells of it late: the vertical position changed with Apply was
     *  the old one at the next open (owner, 2026-12-23). */
    static void follow(AppGridConfig *config, QObject *owner, const std::function<bool()> &mayReload = {});

    /** Each setting's range, by name: {"min": …, "max": …} as the settings'
     *  definition (main.xml) gives it - the one place for it, read by the
     *  settings pages (review 2026-12-15, F19-SO). Settings without one are
     *  left out. */
    [[nodiscard]] static QVariantMap ranges(const KCoreConfigSkeleton &config);

private:
    static void reread(AppGridConfig *config);

    AppGridConfig *m_settings = nullptr;
};
