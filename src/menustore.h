/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include "menudocument.h"

#include <QObject>
#include <QString>

#include <functional>
#include <optional>

/**
 * @brief The only class that touches the menu files (docs/menu-editing.md).
 *
 * Writes the user's menu file - the one kmenuedit writes,
 * $XDG_CONFIG_HOME/menus/applications-kmenuedit.menu - and the groups'
 * .directory files in $XDG_DATA_HOME/desktop-directories, then asks KSycoca
 * to read them. What it learnt from KDE (tests/test_menuspec.cpp):
 * - every file is written new and renamed into place (QSaveFile): KSycoca
 *   sees a change by its folder's time;
 * - the menu file is written last, always: KSycoca does not watch
 *   desktop-directories;
 * - KSycoca checks at most every ~1.5 s, so it is asked again after that;
 * - the rebuild runs where it is asked for, ~100 ms for a few hundred apps:
 *   it is asked for on a thread of its own, never the UI's (KSycoca is per
 *   thread in KF6), and the UI thread then only opens the new database.
 */
class MenuStore : public QObject
{
    Q_OBJECT

public:
    explicit MenuStore(QObject *parent = nullptr);

    /** The edit a caller makes: the document in, the edited one out, or
     *  nothing to leave the file as it is. */
    using Change = std::function<std::optional<MenuDocument>(MenuDocument)>;

    /** One edit: the file read fresh (none, or empty: a new one), @p change
     *  applied, the result written. False, and nothing written, when the
     *  file cannot be read or is no menu document - never written over -
     *  when @p change gives nothing, or the write fails. */
    bool edit(const Change &change);

    /** The name and / or the icon of the group at @p path: its
     *  @p directoryFile (a file name; empty when it has none) copied to the
     *  user's desktop-directories if it is not there yet, Name= / Icon= set
     *  - a rename drops the Name[xx]= translations, which would show
     *  instead. A group without one gets a file of its own. */
    bool setGroupLook(const QString &path, const QString &directoryFile, const std::optional<QString> &name, const std::optional<QString> &icon);

    /** A new group's .directory: a file name made from @p name, free in
     *  every data dir ("Tools.directory", "Tools-2.directory"), written with
     *  @p name and @p icon. Its name, or empty when the write failed. */
    QString writeNewDirectory(const QString &name, const QString &icon);

    /** A .directory file's text with Name= and / or Icon= set: the rest as
     *  it was; setting the name drops every Name[xx]=. Missing keys are
     *  added to [Desktop Entry]. */
    [[nodiscard]] static QByteArray directoryText(const QByteArray &current, const std::optional<QString> &name, const std::optional<QString> &icon);

    [[nodiscard]] QString menuFile() const;
    [[nodiscard]] QString directoriesFolder() const;

private:
    [[nodiscard]] std::optional<MenuDocument> read() const;

    QString m_menuFile;
    QString m_directories;
};
