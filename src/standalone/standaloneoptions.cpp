/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "standaloneoptions.h"

#include "system/standalonecli.h"

#include <KLocalizedString>

#include <QCommandLineParser>

namespace
{
// "--daemon" -> "daemon", "--plasmoid-id=" -> "plasmoid-id".
QString optionName(QLatin1String flag)
{
    QString name = QString(flag).mid(2);
    if (name.endsWith(QLatin1Char('='))) {
        name.chop(1);
    }
    return name;
}
}

QList<QCommandLineOption> StandaloneOptions::commandLineOptions()
{
    using namespace AppGrid::Standalone;
    return {
        QCommandLineOption(optionName(FlagDaemon), i18nc("@info:shell", "Start as the resident daemon, without showing the launcher.")),
        QCommandLineOption(optionName(FlagAtLogin), i18nc("@info:shell", "Start the daemon if the settings want it ready at login, else nothing.")),
        QCommandLineOption(optionName(FlagConfigure), i18nc("@info:shell", "Open the settings window (no launcher needed).")),
        QCommandLineOption(optionName(FlagCompact), i18nc("@info:shell", "Open the launcher collapsed to its search bar.")),
        QCommandLineOption(optionName(FlagReplace), i18nc("@info:shell", "Take over from a running AppGrid.")),
        QCommandLineOption(optionName(FlagPlasmoidId), i18nc("@info:shell", "The panel widget whose button the settings edit."), QStringLiteral("id")),
    };
}

StandaloneOptions StandaloneOptions::fromParser(const QCommandLineParser &parser)
{
    using namespace AppGrid::Standalone;
    StandaloneOptions options;
    options.daemon = parser.isSet(optionName(FlagDaemon));
    options.configure = parser.isSet(optionName(FlagConfigure));
    options.atLogin = parser.isSet(optionName(FlagAtLogin));
    options.compact = parser.isSet(optionName(FlagCompact));
    options.replace = parser.isSet(optionName(FlagReplace));
    options.plasmoidId = parser.value(optionName(FlagPlasmoidId));
    return options;
}

StandaloneOptions StandaloneOptions::parse(const QStringList &arguments)
{
    QCommandLineParser parser;
    parser.addOptions(commandLineOptions());
    // An unknown option is main()'s to refuse; here it is just not set.
    (void)parser.parse(arguments);
    return fromParser(parser);
}

StandaloneOptions::Forward StandaloneOptions::forwardToRunningInstance() const
{
    // --daemon means "be resident, stay hidden" (autostart, the D-Bus/systemd
    // unit); a daemon that already runs is all it asked for. Toggling here
    // opened the launcher at login whenever activation had started it first.
    if (daemon || atLogin) {
        return Forward::Nothing;
    }
    return compact ? Forward::ToggleCompact : Forward::Toggle;
}
