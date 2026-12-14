/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "categorymapping.h"

#include <KLazyLocalizedString>

#include <array>

// freedesktop category tokens → AppGrid display buckets. Each token
// appears at most once; previously this table had silent duplicates
// (DiscBurning and Emulator) that QHash's last-insert-wins semantics
// resolved to whichever entry happened to come second in the file.
const QHash<QString, QString> &categoryMap()
{
    static const QHash<QString, QString> map = {
        // Utilities
        {QStringLiteral("Utility"), QStringLiteral("Utilities")},
        {QStringLiteral("Accessibility"), QStringLiteral("Utilities")},
        {QStringLiteral("Core"), QStringLiteral("Utilities")},
        {QStringLiteral("Legacy"), QStringLiteral("Utilities")},
        {QStringLiteral("Tools"), QStringLiteral("Utilities")},
        {QStringLiteral("TextEditor"), QStringLiteral("Utilities")},
        {QStringLiteral("TextTools"), QStringLiteral("Utilities")},
        {QStringLiteral("Archiving"), QStringLiteral("Utilities")},
        {QStringLiteral("Compression"), QStringLiteral("Utilities")},
        {QStringLiteral("FileManager"), QStringLiteral("Utilities")},
        {QStringLiteral("TerminalEmulator"), QStringLiteral("Utilities")},
        {QStringLiteral("FileTools"), QStringLiteral("Utilities")},
        {QStringLiteral("Filesystem"), QStringLiteral("Utilities")},
        {QStringLiteral("Calculator"), QStringLiteral("Utilities")},
        {QStringLiteral("Clock"), QStringLiteral("Utilities")},
        {QStringLiteral("ConsoleOnly"), QStringLiteral("Utilities")},
        {QStringLiteral("Viewer"), QStringLiteral("Utilities")},
        {QStringLiteral("PDA"), QStringLiteral("Utilities")},
        // Development
        {QStringLiteral("Development"), QStringLiteral("Development")},
        {QStringLiteral("IDE"), QStringLiteral("Development")},
        {QStringLiteral("Debugger"), QStringLiteral("Development")},
        {QStringLiteral("RevisionControl"), QStringLiteral("Development")},
        {QStringLiteral("WebDevelopment"), QStringLiteral("Development")},
        {QStringLiteral("Building"), QStringLiteral("Development")},
        {QStringLiteral("Translation"), QStringLiteral("Development")},
        {QStringLiteral("GUIDesigner"), QStringLiteral("Development")},
        {QStringLiteral("Profiling"), QStringLiteral("Development")},
        // Graphics
        {QStringLiteral("Graphics"), QStringLiteral("Graphics")},
        {QStringLiteral("2DGraphics"), QStringLiteral("Graphics")},
        {QStringLiteral("3DGraphics"), QStringLiteral("Graphics")},
        {QStringLiteral("RasterGraphics"), QStringLiteral("Graphics")},
        {QStringLiteral("VectorGraphics"), QStringLiteral("Graphics")},
        {QStringLiteral("Photography"), QStringLiteral("Graphics")},
        {QStringLiteral("ImageProcessing"), QStringLiteral("Graphics")},
        {QStringLiteral("Scanning"), QStringLiteral("Graphics")},
        {QStringLiteral("OCR"), QStringLiteral("Graphics")},
        {QStringLiteral("Publishing"), QStringLiteral("Graphics")},
        {QStringLiteral("Art"), QStringLiteral("Graphics")},
        // Internet
        {QStringLiteral("Network"), QStringLiteral("Internet")},
        {QStringLiteral("WebBrowser"), QStringLiteral("Internet")},
        {QStringLiteral("Email"), QStringLiteral("Internet")},
        {QStringLiteral("Chat"), QStringLiteral("Internet")},
        {QStringLiteral("InstantMessaging"), QStringLiteral("Internet")},
        {QStringLiteral("IRCClient"), QStringLiteral("Internet")},
        {QStringLiteral("FileTransfer"), QStringLiteral("Internet")},
        {QStringLiteral("P2P"), QStringLiteral("Internet")},
        {QStringLiteral("RemoteAccess"), QStringLiteral("Internet")},
        {QStringLiteral("News"), QStringLiteral("Internet")},
        {QStringLiteral("Feed"), QStringLiteral("Internet")},
        {QStringLiteral("Telephony"), QStringLiteral("Internet")},
        // Registered categories that were missing and landed in "Other"
        // (review 2026-12-14, A7-DS).
        {QStringLiteral("Dialup"), QStringLiteral("Internet")},
        {QStringLiteral("HamRadio"), QStringLiteral("Internet")},
        {QStringLiteral("TelephonyTools"), QStringLiteral("Internet")},
        {QStringLiteral("VideoConference"), QStringLiteral("Internet")},
        // Multimedia
        // DiscBurning lives here (Brasero, K3b, GNOME-Disks) — most
        // disc-burning workflows are media-authoring, not utility.
        {QStringLiteral("AudioVideo"), QStringLiteral("Multimedia")},
        {QStringLiteral("Audio"), QStringLiteral("Multimedia")},
        {QStringLiteral("Video"), QStringLiteral("Multimedia")},
        {QStringLiteral("AudioVideoEditing"), QStringLiteral("Multimedia")},
        {QStringLiteral("Music"), QStringLiteral("Multimedia")},
        {QStringLiteral("Player"), QStringLiteral("Multimedia")},
        {QStringLiteral("Recorder"), QStringLiteral("Multimedia")},
        {QStringLiteral("Midi"), QStringLiteral("Multimedia")},
        {QStringLiteral("Mixer"), QStringLiteral("Multimedia")},
        {QStringLiteral("Sequencer"), QStringLiteral("Multimedia")},
        {QStringLiteral("TV"), QStringLiteral("Multimedia")},
        {QStringLiteral("Tuner"), QStringLiteral("Multimedia")},
        {QStringLiteral("DiscBurning"), QStringLiteral("Multimedia")},
        // Office
        {QStringLiteral("Office"), QStringLiteral("Office")},
        {QStringLiteral("Calendar"), QStringLiteral("Office")},
        {QStringLiteral("ContactManagement"), QStringLiteral("Office")},
        {QStringLiteral("Database"), QStringLiteral("Office")},
        {QStringLiteral("Dictionary"), QStringLiteral("Office")},
        {QStringLiteral("Finance"), QStringLiteral("Office")},
        {QStringLiteral("Presentation"), QStringLiteral("Office")},
        {QStringLiteral("ProjectManagement"), QStringLiteral("Office")},
        {QStringLiteral("Spreadsheet"), QStringLiteral("Office")},
        {QStringLiteral("WordProcessor"), QStringLiteral("Office")},
        {QStringLiteral("Documentation"), QStringLiteral("Office")},
        {QStringLiteral("Chart"), QStringLiteral("Office")},
        {QStringLiteral("FlowChart"), QStringLiteral("Office")},
        // Games
        // Emulator lives here (RetroArch, MAME, Dolphin) — game
        // emulators are the common case. Virtualisation engines tag
        // System;Emulator so they resolve to System on first hit.
        {QStringLiteral("Game"), QStringLiteral("Games")},
        {QStringLiteral("Shooter"), QStringLiteral("Games")},
        {QStringLiteral("ActionGame"), QStringLiteral("Games")},
        {QStringLiteral("AdventureGame"), QStringLiteral("Games")},
        {QStringLiteral("ArcadeGame"), QStringLiteral("Games")},
        {QStringLiteral("BoardGame"), QStringLiteral("Games")},
        {QStringLiteral("BlocksGame"), QStringLiteral("Games")},
        {QStringLiteral("CardGame"), QStringLiteral("Games")},
        {QStringLiteral("LogicGame"), QStringLiteral("Games")},
        {QStringLiteral("Simulation"), QStringLiteral("Games")},
        {QStringLiteral("SportsGame"), QStringLiteral("Games")},
        {QStringLiteral("StrategyGame"), QStringLiteral("Games")},
        {QStringLiteral("RolePlaying"), QStringLiteral("Games")},
        {QStringLiteral("Emulator"), QStringLiteral("Games")},
        {QStringLiteral("KidsGame"), QStringLiteral("Games")},
        // "A simple amusement", registered beside the games (review
        // 2026-12-14 second round, A3-GLM).
        {QStringLiteral("Amusement"), QStringLiteral("Games")},
        // Education & Science
        {QStringLiteral("Education"), QStringLiteral("Education")},
        {QStringLiteral("Science"), QStringLiteral("Education")},
        {QStringLiteral("ArtificialIntelligence"), QStringLiteral("Education")},
        {QStringLiteral("ComputerScience"), QStringLiteral("Education")},
        {QStringLiteral("Geoscience"), QStringLiteral("Education")},
        {QStringLiteral("Humanities"), QStringLiteral("Education")},
        {QStringLiteral("Maps"), QStringLiteral("Education")},
        {QStringLiteral("MedicalSoftware"), QStringLiteral("Education")},
        {QStringLiteral("NumericalAnalysis"), QStringLiteral("Education")},
        {QStringLiteral("ParallelComputing"), QStringLiteral("Education")},
        {QStringLiteral("Math"), QStringLiteral("Education")},
        {QStringLiteral("Astronomy"), QStringLiteral("Education")},
        {QStringLiteral("Chemistry"), QStringLiteral("Education")},
        {QStringLiteral("Geography"), QStringLiteral("Education")},
        {QStringLiteral("Languages"), QStringLiteral("Education")},
        {QStringLiteral("Engineering"), QStringLiteral("Education")},
        {QStringLiteral("Physics"), QStringLiteral("Education")},
        {QStringLiteral("Biology"), QStringLiteral("Education")},
        {QStringLiteral("Geology"), QStringLiteral("Education")},
        {QStringLiteral("Electronics"), QStringLiteral("Education")},
        {QStringLiteral("Robotics"), QStringLiteral("Education")},
        {QStringLiteral("DataVisualization"), QStringLiteral("Education")},
        {QStringLiteral("Economy"), QStringLiteral("Education")},
        {QStringLiteral("Electricity"), QStringLiteral("Education")},
        {QStringLiteral("History"), QStringLiteral("Education")},
        {QStringLiteral("Literature"), QStringLiteral("Education")},
        {QStringLiteral("Construction"), QStringLiteral("Education")},
        // System
        {QStringLiteral("System"), QStringLiteral("System")},
        {QStringLiteral("Settings"), QStringLiteral("System")},
        {QStringLiteral("DesktopSettings"), QStringLiteral("System")},
        {QStringLiteral("Monitor"), QStringLiteral("System")},
        {QStringLiteral("Security"), QStringLiteral("System")},
        {QStringLiteral("PackageManager"), QStringLiteral("System")},
        {QStringLiteral("HardwareSettings"), QStringLiteral("System")},
        {QStringLiteral("Printing"), QStringLiteral("System")},
        {QStringLiteral("Virtualization"), QStringLiteral("System")},
    };
    return map;
}

QString mapCategoryToken(const QString &token)
{
    return categoryMap().value(token);
}

namespace
{
// The buckets: English token (the key everything else uses), the label shown
// (kli18n marks it for extraction; translated at use) and the -symbolic icon
// KDE's own menu (.directory files) ships, so the bar matches Kickoff. "Other"
// is the fallback for an app no token maps; it stays last.
struct Bucket {
    QLatin1StringView key;
    KLazyLocalizedString label;
    QLatin1StringView icon;
};
constexpr std::array kBuckets{
    Bucket{QLatin1StringView("Utilities"), kli18n("Utilities"), QLatin1StringView("applications-utilities-symbolic")},
    Bucket{QLatin1StringView("Development"), kli18n("Development"), QLatin1StringView("applications-development-symbolic")},
    Bucket{QLatin1StringView("Graphics"), kli18n("Graphics"), QLatin1StringView("applications-graphics-symbolic")},
    Bucket{QLatin1StringView("Internet"), kli18n("Internet"), QLatin1StringView("applications-internet-symbolic")},
    Bucket{QLatin1StringView("Multimedia"), kli18n("Multimedia"), QLatin1StringView("applications-multimedia-symbolic")},
    Bucket{QLatin1StringView("Office"), kli18n("Office"), QLatin1StringView("applications-office-symbolic")},
    Bucket{QLatin1StringView("Games"), kli18n("Games"), QLatin1StringView("applications-games-symbolic")},
    Bucket{QLatin1StringView("Education"), kli18n("Education"), QLatin1StringView("applications-education-symbolic")},
    Bucket{QLatin1StringView("System"), kli18n("System"), QLatin1StringView("applications-system-symbolic")},
    Bucket{QLatin1StringView("Other"), kli18n("Other"), QLatin1StringView("applications-other-symbolic")},
};

const Bucket *findBucket(const QString &bucket)
{
    for (const Bucket &entry : kBuckets) {
        if (entry.key == bucket) {
            return &entry;
        }
    }
    return nullptr;
}
}

QStringList bucketNames()
{
    QStringList names;
    for (const Bucket &entry : kBuckets) {
        names.append(entry.key);
    }
    return names;
}

QString bucketLabel(const QString &bucket)
{
    const Bucket *entry = findBucket(bucket);
    return entry ? entry->label.toString(TRANSLATION_DOMAIN) : bucket;
}

QString bucketIcon(const QString &bucket)
{
    const Bucket *entry = findBucket(bucket);
    return entry ? QString(entry->icon) : QString(kBuckets.back().icon);
}
