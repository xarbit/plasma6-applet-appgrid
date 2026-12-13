/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include <QObject>

class AppGridConfig;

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

private:
    AppGridConfig *m_settings = nullptr;
};
