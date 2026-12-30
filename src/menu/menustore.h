/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include "menu/menudocument.h"

#include <QDateTime>
#include <QList>
#include <QObject>
#include <QSet>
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
     *  instead. A group without one gets a file of its own. The file that
     *  names the group then (the new one for a group without), or nothing
     *  when it could not be written. */
    std::optional<QString>
    setGroupLook(const QString &path, const QString &directoryFile, const std::optional<QString> &name, const std::optional<QString> &icon);

    /** As setGroupLook, for a group whose @p directoryFile names other
     *  groups too - a package's "More" in several categories: a file of
     *  its own, its text taken from the shared one, with @p name and / or
     *  @p icon, named for this group alone (<Directory>); the others keep
     *  theirs (review 2026-12-20, K3). Its name, or empty when nothing
     *  could be written. */
    QString setGroupLookApart(const QString &path, const QString &directoryFile, const std::optional<QString> &name, const std::optional<QString> &icon);

    /** A new group's .directory: a file name made from @p name, free in
     *  every data dir ("Tools.directory", "Tools-2.directory"), written with
     *  @p name and @p icon - the state before it saved first, as before
     *  any edit. Its name, or empty when the state or the file could not be
     *  written. */
    QString writeNewDirectory(const QString &name, const QString &icon);

    /** The group at @p path back to the system's: what the menu file says
     *  about it (MenuEdits::restoreDefault), and the user's copy of its
     *  @p directoryFile where a package has one of that name - its rename
     *  and icon. One edit. */
    /** @p shared: other groups name @p directoryFile too - the user's copy
     *  of it stays theirs. A file of the group's own no menu names after it
     *  goes. */
    bool restoreGroup(const QString &path, const QString &directoryFile, bool shared = false);

    /** A .directory file's text with Name= and / or Icon= set: the rest as
     *  it was; setting the name drops every Name[xx]=, the icon every
     *  Icon[xx]=. Missing keys are added to [Desktop Entry]. */
    [[nodiscard]] static QByteArray directoryText(const QByteArray &current, const std::optional<QString> &name, const std::optional<QString> &icon);

    /** The menus that take no app moved or copied in: those marked
     *  <OnlyUnallocated/> (Plasma's "Lost & Found") - an app moved into one
     *  leaves the menu (KSycoca keeps it allocated where it was). Read from
     *  the system's menu file, as KDE finds it (XDG_MENU_PREFIX), then the
     *  user's, which comes after it and may move one. */
    [[nodiscard]] QSet<QString> unallocatedMenus() const;

    /** Whether @p directoryFile is one of the user's own, no package's: a
     *  group made in AppGrid or the Menu Editor, which has no default to
     *  restore. */
    [[nodiscard]] static bool isOwnDirectoryFile(const QString &directoryFile);

    /** Whether the user's menu changed the group at @p path: the menu file
     *  says something there, or the user has a copy of its @p directoryFile
     *  - what Restore Default would undo (review 2026-12-20, U4). */
    [[nodiscard]] bool hasChanges(const QString &path, const QString &directoryFile) const;
    /** Whether the user's menu sets an order of its own at @p path: what
     *  Sort A-Z would throw away (review 2026-12-20, U3). */
    [[nodiscard]] bool hasOwnOrder(const QString &path) const;

    [[nodiscard]] QString menuFile() const;
    [[nodiscard]] QString directoriesFolder() const;

    /** A saved state of the user's menu: the menu file (or that there was
     *  none) and the user's desktop-directories, as they were then. */
    struct SavedState {
        QString id;
        QDateTime when;
        /** The menu before AppGrid's first change: kept for good. */
        bool first = false;
    };

    /** The saved states, newest first, the first one last. */
    [[nodiscard]] QList<SavedState> savedStates() const;

    /** The ids of the states that are the menu as it is now: restoring
     *  one would change nothing. Reads every state whole. */
    [[nodiscard]] QStringList currentStates() const;

    /** The edits of one sitting share the state saved before the first of
     *  them: until the launcher closes (this) or kEditPhaseIdleMs pass with
     *  no edit, the next edit saves none. Every AppGrid on the machine
     *  shares the sitting (a file in the states folder). */
    void endEditPhase();
    static constexpr qint64 kEditPhaseIdleMs = 120'000;

    /** The menu before AppGrid changes anything: saved once, before its
     *  first edit, and never replaced. False when it could not be saved. */
    bool saveFirstState();

    /** The menu as it is now, as a state of its own. A state older than
     *  another just like it goes - restores back and forth, a change made
     *  and undone, keep one - then the oldest beyond kKeptStates. */
    bool saveState();

    /** The menu put back as it was in state @p id: the menu file (removed
     *  when there was none), the state's .directory files; one made since
     *  is removed only if a package has one of its name (a rename) or no
     *  menu file names it any more - Wine's own, say, stay. The menu as it
     *  is now is saved first, so a restore can be undone the same way.
     *  The state that is the menu now: nothing written, nothing saved. */
    bool restoreState(const QString &id);

    [[nodiscard]] QString statesFolder() const;

    /** The states kept besides the first. */
    static constexpr int kKeptStates = 20;

Q_SIGNALS:
    /** A menu any store of this process wrote is in the KSycoca database
     *  on disk, and this thread's next KSycoca read opens it.
     *  KSycoca::databaseChanged may never come: a KSycoca read in the
     *  ~500 ms before KDirWatch tells of the new file opens it quietly. */
    void rebuilt();

private:
    [[nodiscard]] std::optional<MenuDocument> read() const;
    /** A .directory file name free in every data dir, made from @p name
     *  ("Tools.directory", "Tools-2.directory"). */
    [[nodiscard]] static QString freeDirectoryFile(const QString &name);
    /** Before an edit: the first state before the first edit ever; then a
     *  state before the first edit of a sitting (endEditPhase). */
    bool saveStateBeforeEdit();
    // The sitting's mark: its time the last edit's.
    [[nodiscard]] QString editPhaseFile() const;
    bool saveStateAs(const QString &id);
    [[nodiscard]] static bool hasFirstState(const QList<SavedState> &states);
    // What state @p id holds, and the menu now, as fingerprintOf hashes it.
    [[nodiscard]] QByteArray fingerprintOfState(const QString &id) const;
    [[nodiscard]] QByteArray fingerprintNow() const;

    QString m_menuFile;
    QString m_directories;
    QString m_states;
};
