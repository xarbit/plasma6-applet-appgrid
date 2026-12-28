/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include <QString>
#include <QStringList>
#include <QVector>

struct AppEntry;

/**
 * The words an app is found by beyond its own translated fields: the
 * untranslated ones, so an English word finds it in every language
 * ("console" finds Konsole under a German desktop), and the words of the
 * apps it shares a specific kind with, so "console" finds every terminal,
 * not only the one whose .desktop file says it. Nothing here is a fixed
 * list: it is all read from the installed .desktop files.
 */
namespace SearchTerms
{
/** The untranslated Name, GenericName and Keywords of @p desktopFile that
 *  @p translated (the app's translated name, generic name and keywords)
 *  lacks; empty where the desktop's language is English anyway. */
[[nodiscard]] QStringList untranslated(const QString &desktopFile, const QStringList &translated, QString *name = nullptr);

/** The same, whatever the desktop's language: what untranslated() reads.
 *  @p name, when given, gets the untranslated Name: another app's name,
 *  never lent (addRelated()). */
[[nodiscard]] QStringList untranslatedOf(const QString &desktopFile, const QStringList &translated, QString *name = nullptr);

/** The words of @p categories' specific kinds (isSpecificCategory()), their
 *  names split into words: "Email", "Terminal Emulator", "Web Browser". An
 *  app says what it is by them, so they are words of its own - in every
 *  language: "email" finds Thunderbird, whose texts only say "mail". */
[[nodiscard]] QStringList kindWords(const QStringList &categories);

/** Whether @p categories name the running desktop (XDG_CURRENT_DESKTOP:
 *  "KDE" under Plasma): an app made for it, the likelier answer when all
 *  else is equal. */
[[nodiscard]] bool isNative(const QStringList &categories);

/** Whether @p category (a freedesktop Categories value) names a kind of app
 *  narrow enough to share words: TerminalEmulator, WebBrowser, TextEditor.
 *  Not a main category (System, Utility, ...), a toolkit or desktop
 *  marker (KDE, Qt, GTK, ...) or a vendor's own X- one. */
[[nodiscard]] bool isSpecificCategory(const QString &category);

/** Fill each app's relatedTerms: the keywords, generic names and untranslated
 *  words of the other apps of its specific categories, minus its own words
 *  and the apps' names, translated or not. A kind with more than a dozen
 *  apps is too broad to share words. The same apps give the same words in
 *  every session. */
void addRelated(QVector<AppEntry> &apps);
}
