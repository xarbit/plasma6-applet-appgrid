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
 * The launcher's settings as every AppGrid front end shares them: the
 * daemon's appgridrc, read through the generated AppGridConfig. The daemon
 * edits them (its settings window); the panel applet in plasmashell reads them
 * here and follows every save, so both launchers look the same (Z2). A save
 * from the other process reloads the values, and AppGridConfig announces each
 * one that changed.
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
     *  daemon: a save of its own is pending, and its change wins). The watch
     *  lives as long as @p owner. The panel's settings follow the daemon's
     *  this way, and the daemon follows a migration or a hand edit (review
     *  2026-12-13, D2-MI). */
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
