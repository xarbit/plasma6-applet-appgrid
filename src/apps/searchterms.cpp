/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "apps/searchterms.h"

#include "apps/appmodel.h"

#include <KConfigGroup>
#include <KDesktopFile>
#include <KLocalizedString>

#include <QHash>
#include <QSet>

#include <algorithm>

namespace SearchTerms
{
namespace
{
// A kind with more apps than this is too broad to share words: "Game"
// would hand every game every other game's keywords.
constexpr qsizetype kMaxKindSize = 12;

QSet<QString> folded(const QStringList &words)
{
    QSet<QString> out;
    for (const QString &word : words) {
        out.insert(word.toCaseFolded());
    }
    return out;
}

bool desktopIsEnglish()
{
    const QStringList languages = KLocalizedString::languages();
    const QString first = languages.value(0);
    return first.isEmpty() || first == QLatin1String("C") || first.startsWith(QLatin1String("en"));
}
}

QStringList untranslatedOf(const QString &desktopFile, const QStringList &translated, QString *name)
{
    if (desktopFile.isEmpty()) {
        return {};
    }
    const KDesktopFile file(desktopFile);
    const KConfigGroup group = file.desktopGroup();
    const QString untranslatedName = group.readEntryUntranslated("Name");
    if (name) {
        *name = untranslatedName;
    }
    QStringList words{untranslatedName, group.readEntryUntranslated("GenericName")};
    words += group.readEntryUntranslated("Keywords").split(QLatin1Char(';'), Qt::SkipEmptyParts);

    const QSet<QString> known = folded(translated);
    QStringList out;
    QSet<QString> seen;
    for (const QString &word : std::as_const(words)) {
        const QString trimmed = word.trimmed();
        const QString key = trimmed.toCaseFolded();
        if (!trimmed.isEmpty() && !known.contains(key) && !seen.contains(key)) {
            seen.insert(key);
            out.append(trimmed);
        }
    }
    return out;
}

QStringList untranslated(const QString &desktopFile, const QStringList &translated, QString *name)
{
    // Under an English desktop the translated fields are the untranslated
    // ones: no second read of the file.
    return desktopIsEnglish() ? QStringList() : untranslatedOf(desktopFile, translated, name);
}

QStringList kindWords(const QStringList &categories)
{
    QStringList out;
    for (const QString &category : categories) {
        if (!isSpecificCategory(category)) {
            continue;
        }
        // "TerminalEmulator" → "Terminal Emulator"; "IDE", "TV" stay whole.
        QString words;
        for (qsizetype i = 0; i < category.size(); ++i) {
            const QChar c = category.at(i);
            if (i > 0 && c.isUpper() && category.at(i - 1).isLower()) {
                words += QLatin1Char(' ');
            }
            words += c;
        }
        if (!out.contains(words)) {
            out.append(words);
        }
    }
    return out;
}

bool isNative(const QStringList &categories)
{
    static const QStringList desktops = qEnvironmentVariable("XDG_CURRENT_DESKTOP").split(QLatin1Char(':'), Qt::SkipEmptyParts);
    return std::any_of(desktops.cbegin(), desktops.cend(), [&categories](const QString &desktop) {
        return categories.contains(desktop, Qt::CaseInsensitive);
    });
}

bool isSpecificCategory(const QString &category)
{
    static const QSet<QString> broad{
        // The main categories (Desktop Menu Specification).
        QStringLiteral("AudioVideo"),
        QStringLiteral("Audio"),
        QStringLiteral("Video"),
        QStringLiteral("Development"),
        QStringLiteral("Education"),
        QStringLiteral("Game"),
        QStringLiteral("Graphics"),
        QStringLiteral("Network"),
        QStringLiteral("Office"),
        QStringLiteral("Science"),
        QStringLiteral("Settings"),
        QStringLiteral("System"),
        QStringLiteral("Utility"),
        // Toolkits and desktops, and the spec's markers that say how, not what.
        QStringLiteral("KDE"),
        QStringLiteral("GNOME"),
        QStringLiteral("GTK"),
        QStringLiteral("Qt"),
        QStringLiteral("XFCE"),
        QStringLiteral("DDE"),
        QStringLiteral("Motif"),
        QStringLiteral("Java"),
        QStringLiteral("ConsoleOnly"),
        // Reserved and other categories that say where an app belongs, not
        // what kind it is: GNOME's "Core" marks its file manager and help
        // viewer alike.
        QStringLiteral("Core"),
        QStringLiteral("Screensaver"),
        QStringLiteral("TrayIcon"),
        QStringLiteral("Applet"),
        QStringLiteral("Shell"),
        QStringLiteral("Documentation"),
    };
    return !category.isEmpty() && !category.startsWith(QLatin1String("X-")) && !broad.contains(category);
}

void addRelated(QVector<AppEntry> &apps)
{
    QHash<QString, QVector<qsizetype>> kinds;
    for (qsizetype i = 0; i < apps.size(); ++i) {
        apps[i].relatedTerms.clear();
        for (const QString &category : std::as_const(apps.at(i).desktopCategories)) {
            if (isSpecificCategory(category)) {
                kinds[category].append(i);
            }
        }
    }

    // In a fixed order, whatever the hash's: the same words every session.
    QStringList kindNames = kinds.keys();
    kindNames.sort();
    for (const QString &kindName : std::as_const(kindNames)) {
        const QVector<qsizetype> &members = kinds.value(kindName);
        if (members.size() < 2 || members.size() > kMaxKindSize) {
            continue;
        }
        // Another app's name is never a word for this one: "konsole" must
        // not find every terminal.
        QSet<QString> names;
        for (const qsizetype i : members) {
            names.insert(apps.at(i).name.toCaseFolded());
            // And its untranslated one: "Files" is Nautilus's, whatever
            // "Dateien" says.
            if (!apps.at(i).untranslatedName.isEmpty()) {
                names.insert(apps.at(i).untranslatedName.toCaseFolded());
            }
        }
        for (const qsizetype i : members) {
            AppEntry &app = apps[i];
            QSet<QString> own = folded(app.keywords + app.searchTerms);
            own.insert(app.genericName.toCaseFolded());
            for (const QString &word : std::as_const(app.relatedTerms)) {
                own.insert(word.toCaseFolded());
            }
            for (const qsizetype j : members) {
                if (j == i) {
                    continue;
                }
                const AppEntry &other = apps.at(j);
                QStringList words = other.keywords + other.searchTerms;
                words.prepend(other.genericName);
                for (const QString &word : std::as_const(words)) {
                    const QString key = word.toCaseFolded();
                    if (!word.isEmpty() && !own.contains(key) && !names.contains(key)) {
                        own.insert(key);
                        app.relatedTerms.append(word);
                    }
                }
            }
        }
    }
}
}
