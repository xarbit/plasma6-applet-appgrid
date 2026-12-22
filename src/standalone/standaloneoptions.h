/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include <QCommandLineOption>
#include <QList>
#include <QString>
#include <QStringList>

class QCommandLineParser;

/** What the `appgrid` command line asks for. */
struct StandaloneOptions {
    // --daemon: started by D-Bus/systemd activation, not an explicit user
    // trigger. Stay hidden and let the activating method call (queued by D-Bus
    // until the service name is up) drive the window.
    bool daemon = false;
    // --configure: the settings window, in a process of its own and without
    // the launcher (SettingsProcess).
    bool configure = false;
    // --at-login: the autostart entry; start the daemon only where it is
    // wanted (LoginStart).
    bool atLogin = false;
    // --compact: open collapsed to the search bar (the secondary "Open in
    // Compact Mode" shortcut fired while we were not yet running).
    bool compact = false;
    // --replace: take over from a running (stale) daemon the plasmoid is
    // quitting after an upgrade.
    bool replace = false;
    // --plasmoid-id=<id>: the widget this start is for - the one that opened
    // the settings (the daemon edits its panel button) or toggled. Empty when launched directly
    // (terminal / autostart), which clears any button-edit binding.
    QString plasmoidId;

    [[nodiscard]] static StandaloneOptions parse(const QStringList &arguments);

    /** The options above, with their --help text: main() adds them to its
     *  parser beside --help and --version, and an unknown option is refused
     *  instead of toggling the launcher (review 2026-12-13, D10-DS). */
    [[nodiscard]] static QList<QCommandLineOption> commandLineOptions();
    /** The options from a parser that has processed commandLineOptions(). */
    [[nodiscard]] static StandaloneOptions fromParser(const QCommandLineParser &parser);

    // What a second launch asks the already running daemon to do.
    enum class Forward {
        Nothing, // --daemon, --at-login: autostart or activation, not a user trigger
        ToggleCompact,
        Toggle,
    };
    [[nodiscard]] Forward forwardToRunningInstance() const;
};
