/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "menu/menustore.h"

#include "appgrid_debug.h"
#include "menu/menuedits.h"

#include <KSycoca>
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QDirIterator>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QPointer>
#include <QSaveFile>
#include <QSet>
#include <QStandardPaths>
#include <QThread>
#include <QThreadPool>
#include <QTimeZone>
#include <QTimer>

#include <algorithm>
#include <atomic>
#include <utility>

namespace
{
// KSycoca checks the folders' times at most every ~1.5 s (each thread's
// its own); asked again after that.
constexpr int kIntervalMs = 2000;

// The rebuild, off the UI thread. KSycoca is per thread in KF6 and rebuilds
// in the thread that asks: ~100 ms for a few hundred apps, more on a slower
// machine - a stutter right as an app is dropped. One at a time; asked for
// while one runs, one more after it, so the UI thread never finds the
// database older than the files and rebuilds it itself. The state is the
// UI thread's.
struct Rebuild {
    bool running = false;
    bool again = false;
    // The process's stores (each launcher has one: the panel's applets
    // share plasmashell), all told when a round is in - KSycoca is the
    // process's, and so is a lost databaseChanged.
    QList<QPointer<MenuStore>> stores;
};

Rebuild &rebuildState()
{
    static Rebuild state;
    return state;
}

void startRebuild();

// The rebuilds' own thread: one, so a round waits out its predecessor's
// interval on the same KSycoca, and the wait holds up nothing else (the
// global pool serves other work, the web icons for one). Ended, and a
// running rebuild waited for, while the application goes down - at exit()
// KConfig's state is gone and a rebuild still reading files crashes - and
// none started after that; one still waiting out the interval is dropped,
// so quitting right after an edit does not wait for it.
QThreadPool *s_rebuildPool = nullptr;
std::atomic_bool s_rebuildsEnded = false;

QThreadPool *rebuildPool()
{
    if (!s_rebuildPool && !s_rebuildsEnded) {
        s_rebuildPool = new QThreadPool;
        s_rebuildPool->setMaxThreadCount(1);
        qAddPostRoutine([] {
            s_rebuildsEnded = true;
            delete std::exchange(s_rebuildPool, nullptr);
        });
    }
    return s_rebuildPool;
}

// Back on the UI thread: another round if one was asked for meanwhile, else
// the UI thread's KSycoca opens the new database (nothing is newer than it:
// no rebuild) - asked again after the interval, in case its own check was
// too soon after an earlier one; by then its next read opens the new
// database, and every store is told. Not left to KSycoca::databaseChanged
// alone: it comes from KDirWatch ~500 ms after the file, and not at all
// when a read of KSycoca opened the file in between (KService 6,
// slotDatabaseChanged) - a restore showed nothing until AppGrid was
// started again.
void finishRebuild()
{
    Rebuild &state = rebuildState();
    state.running = false;
    if (state.again) {
        state.again = false;
        startRebuild();
        return;
    }
    KSycoca::self()->ensureCacheValid();
    QTimer::singleShot(kIntervalMs, QCoreApplication::instance(), [] {
        if (rebuildState().running) {
            return;
        }
        KSycoca::self()->ensureCacheValid();
        const QList<QPointer<MenuStore>> stores = rebuildState().stores;
        for (const QPointer<MenuStore> &store : stores) {
            if (store) {
                Q_EMIT store->rebuilt();
            }
        }
    });
}

void startRebuild()
{
    Rebuild &state = rebuildState();
    if (state.running) {
        state.again = true;
        return;
    }
    QThreadPool *pool = rebuildPool();
    if (!pool) {
        return;
    }
    state.running = true;
    pool->start([] {
        // This thread's KSycoca checks at most every interval too.
        thread_local QElapsedTimer since;
        while (since.isValid() && since.elapsed() < kIntervalMs && !s_rebuildsEnded) {
            QThread::msleep(50);
        }
        if (s_rebuildsEnded) {
            return;
        }
        KSycoca::self()->ensureCacheValid();
        since.restart();
        // Gone when the application ended meanwhile: nothing to tell.
        if (QCoreApplication *application = QCoreApplication::instance()) {
            QMetaObject::invokeMethod(application, &finishRebuild, Qt::QueuedConnection);
        }
    });
}

const QByteArray kGroup = "[Desktop Entry]";
// A group's own copy of a .directory file other groups share
// (setGroupLookApart): which one it copies.
const QByteArray kCopyOf = "X-AppGrid-CopyOf=";

// A saved state: a folder named by when it was saved, holding the menu
// file's copy (or a marker that there was none) and desktop-directories.
const QString kFirstPrefix = QStringLiteral("first-");
const QString kTimeFormat = QStringLiteral("yyyyMMdd-HHmmss-zzz");
const QString kMenuCopy = QStringLiteral("applications-kmenuedit.menu");
const QString kNoMenu = QStringLiteral("no-menu-file");
const QString kDirectoryCopies = QStringLiteral("desktop-directories");
const QString kPart = QStringLiteral(".part");
// The mark of an edit sitting (MenuStore::endEditPhase), beside the states.
const QString kEditPhase = QStringLiteral("edit-phase");

QStringList directoryFiles(const QString &folder)
{
    return QDir(folder).entryList({QStringLiteral("*.directory")}, QDir::Files, QDir::Name);
}

// @p path removed - or, when that fails, said in the log.
void removeOrSay(const QString &path)
{
    if (!QFile::remove(path) && QFileInfo::exists(path)) {
        qCWarning(APPGRID) << "menu editing: cannot remove" << path;
    }
}

QByteArray contentOf(const QString &path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

// What a state holds, or the menu now, in one hash: @p menu the menu file
// tagged with what it is ("menu" and its content, "none" there was none,
// "missing"), then each .directory file in @p directories, name and
// content. Each piece with its size first: no two inputs read alike.
QByteArray fingerprintOf(const QByteArray &menu, const QString &directories)
{
    QCryptographicHash hash(QCryptographicHash::Sha256);
    const auto add = [&hash](const QByteArray &piece) {
        hash.addData(QByteArray::number(piece.size()).append(':'));
        hash.addData(piece);
    };
    add(menu);
    for (const QString &name : directoryFiles(directories)) {
        add(name.toUtf8());
        add(contentOf(directories + QLatin1Char('/') + name));
    }
    return hash.result();
}

// Every .directory a menu file names: the user's, the merged ones
// (applications-merged: Wine's, say), the system's.
QSet<QString> namedDirectories()
{
    QSet<QString> out;
    const QStringList roots = QStandardPaths::locateAll(QStandardPaths::GenericConfigLocation, QStringLiteral("menus"), QStandardPaths::LocateDirectory);
    for (const QString &root : roots) {
        QDirIterator files(root, {QStringLiteral("*.menu")}, QDir::Files, QDirIterator::Subdirectories);
        while (files.hasNext()) {
            const auto document = MenuDocument::parse(contentOf(files.next()));
            if (!document) {
                continue;
            }
            const QDomNodeList named = document->root().elementsByTagName(QStringLiteral("Directory"));
            for (int i = 0; i < named.count(); ++i) {
                out.insert(named.at(i).toElement().text().trimmed());
            }
        }
    }
    return out;
}

QDateTime timeOf(const QString &id)
{
    QDateTime when = QDateTime::fromString(id.startsWith(kFirstPrefix) ? id.mid(kFirstPrefix.size()) : id, kTimeFormat);
    when.setTimeZone(QTimeZone::UTC);
    return when;
}

bool writeAtomically(const QString &path, const QByteArray &content)
{
    if (!QDir().mkpath(QFileInfo(path).path())) {
        qCWarning(APPGRID) << "menu editing: cannot make the folder of" << path;
        return false;
    }
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(content) != content.size() || !file.commit()) {
        qCWarning(APPGRID) << "menu editing: cannot write" << path << file.errorString();
        return false;
    }
    return true;
}

// A value on one line, as a .desktop file holds it: a backslash escaped
// (it starts an escape there).
QByteArray oneLine(const QString &value)
{
    QString line = value;
    line.replace(QLatin1Char('\n'), QLatin1Char(' ')).replace(QLatin1Char('\r'), QLatin1Char(' '));
    return line.trimmed().replace(QLatin1Char('\\'), QStringLiteral("\\\\")).toUtf8();
}

// The line of the [Desktop Entry] group header, -1 when there is none
// (a line may end in '\r').
qsizetype groupLine(const QList<QByteArray> &lines)
{
    for (qsizetype i = 0; i < lines.size(); ++i) {
        if (lines.at(i).trimmed() == kGroup) {
            return i;
        }
    }
    return -1;
}

// The line after the [Desktop Entry] group at @p header: the next group's
// header, or the end.
qsizetype groupEnd(const QList<QByteArray> &lines, qsizetype header)
{
    for (qsizetype i = header + 1; i < lines.size(); ++i) {
        if (lines.at(i).trimmed().startsWith('[')) {
            return i;
        }
    }
    return lines.size();
}

// "Name=…", "Name[de]=…", "Name = …": the key before '=' (and its locale).
QByteArray keyOf(const QByteArray &line)
{
    const qsizetype equals = line.indexOf('=');
    return equals < 0 ? QByteArray() : line.left(equals).trimmed();
}
}

MenuStore::MenuStore(QObject *parent)
    : QObject(parent)
    , m_menuFile(QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + QStringLiteral("/menus/applications-kmenuedit.menu"))
    , m_directories(QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + QStringLiteral("/desktop-directories"))
    , m_states(QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + QLatin1Char('/') + QLatin1String(APPGRID_APP_ID "/menu-states"))
{
    QList<QPointer<MenuStore>> &stores = rebuildState().stores;
    stores.removeIf([](const QPointer<MenuStore> &store) {
        return !store;
    });
    stores.append(this);
}

bool MenuStore::hasFirstState(const QList<SavedState> &states)
{
    return std::any_of(states.cbegin(), states.cend(), [](const SavedState &state) {
        return state.first;
    });
}

bool MenuStore::hasChanges(const QString &path, const QString &directoryFile) const
{
    if (!directoryFile.isEmpty() && !directoryFile.contains(QLatin1Char('/')) && QFileInfo::exists(m_directories + QLatin1Char('/') + directoryFile)) {
        return true;
    }
    const auto document = read();
    return document && !document->menus(MenuDocument::normalizedPath(path)).isEmpty();
}

bool MenuStore::hasOwnOrder(const QString &path) const
{
    const auto document = read();
    return document && document->hasLayout(MenuDocument::normalizedPath(path));
}

bool MenuStore::isOwnDirectoryFile(const QString &directoryFile)
{
    if (directoryFile.isEmpty() || directoryFile.contains(QLatin1Char('/'))) {
        return false;
    }
    const QString own = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + QStringLiteral("/desktop-directories/") + directoryFile;
    const QStringList found = QStandardPaths::locateAll(QStandardPaths::GenericDataLocation, QStringLiteral("desktop-directories/") + directoryFile);
    return found.size() == 1 && found.constFirst() == own;
}

QSet<QString> MenuStore::unallocatedMenus() const
{
    const QString name = QString::fromLocal8Bit(qgetenv("XDG_MENU_PREFIX")) + QStringLiteral("applications.menu");
    const QString system = QStandardPaths::locate(QStandardPaths::GenericConfigLocation, QStringLiteral("menus/") + name);
    QHash<QString, bool> marks;
    if (const auto document = MenuDocument::parse(contentOf(system))) {
        marks = document->unallocatedMarks();
    }
    if (const auto user = read()) {
        marks = user->unallocatedMarks(marks);
        // Moved, its mark goes along (the spec applies moves after merging).
        for (const auto &move : user->moves()) {
            QHash<QString, bool> moved;
            for (auto it = marks.cbegin(); it != marks.cend(); ++it) {
                moved.insert(it.key().startsWith(move.from) ? move.to + it.key().mid(move.from.size()) : it.key(), it.value());
            }
            marks = moved;
        }
    }
    QSet<QString> out;
    for (auto it = marks.cbegin(); it != marks.cend(); ++it) {
        if (it.value()) {
            out.insert(it.key());
        }
    }
    return out;
}

QString MenuStore::statesFolder() const
{
    return m_states;
}

QByteArray MenuStore::fingerprintOfState(const QString &id) const
{
    const QString folder = m_states + QLatin1Char('/') + id + QLatin1Char('/');
    const QByteArray menu = QFileInfo::exists(folder + kNoMenu) ? QByteArray("none")
        : QFileInfo::exists(folder + kMenuCopy)                 ? "menu" + contentOf(folder + kMenuCopy)
                                                                : QByteArray("missing");
    return fingerprintOf(menu, folder + kDirectoryCopies);
}

QByteArray MenuStore::fingerprintNow() const
{
    return fingerprintOf(QFileInfo::exists(m_menuFile) ? "menu" + contentOf(m_menuFile) : QByteArray("none"), m_directories);
}

QStringList MenuStore::currentStates() const
{
    const QByteArray now = fingerprintNow();
    QStringList out;
    for (const SavedState &state : savedStates()) {
        if (fingerprintOfState(state.id) == now) {
            out << state.id;
        }
    }
    return out;
}

QList<MenuStore::SavedState> MenuStore::savedStates() const
{
    QList<SavedState> out;
    QStringList ids = QDir(m_states).entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name | QDir::Reversed);
    for (const QString &id : std::as_const(ids)) {
        if (!id.endsWith(kPart) && timeOf(id).isValid()) {
            out.append({id, timeOf(id), id.startsWith(kFirstPrefix)});
        }
    }
    // The first one last; the others newest first (their names sort by time).
    std::stable_partition(out.begin(), out.end(), [](const SavedState &state) {
        return !state.first;
    });
    return out;
}

namespace
{
// The sitting goes on: its mark's time @p now.
void markEditPhase(const QString &file, const QDateTime &now)
{
    QFile mark(file);
    if (!mark.open(QIODevice::WriteOnly) || !mark.setFileTime(now, QFileDevice::FileModificationTime)) {
        qCWarning(APPGRID) << "menu editing: cannot mark the edit sitting in" << file;
    }
}
}

QString MenuStore::editPhaseFile() const
{
    return m_states + QLatin1Char('/') + kEditPhase;
}

void MenuStore::endEditPhase()
{
    removeOrSay(editPhaseFile());
}

bool MenuStore::saveStateAs(const QString &id)
{
    // Written whole into a folder of its own, then renamed into place: a
    // crash or a second AppGrid never leaves half a state.
    const QString target = m_states + QLatin1Char('/') + id;
    const QString part = target + kPart;
    QDir(part).removeRecursively();
    if (!QDir().mkpath(part + QLatin1Char('/') + kDirectoryCopies)) {
        qCWarning(APPGRID) << "menu editing: cannot save a state in" << part;
        return false;
    }
    bool copied = QFileInfo::exists(m_menuFile) ? QFile::copy(m_menuFile, part + QLatin1Char('/') + kMenuCopy)
                                                : QFile(part + QLatin1Char('/') + kNoMenu).open(QIODevice::WriteOnly);
    for (const QString &name : directoryFiles(m_directories)) {
        copied = copied && QFile::copy(m_directories + QLatin1Char('/') + name, part + QLatin1Char('/') + kDirectoryCopies + QLatin1Char('/') + name);
    }
    if (!copied || !QDir().rename(part, target)) {
        qCWarning(APPGRID) << "menu editing: cannot save a state as" << target;
        QDir(part).removeRecursively();
        return false;
    }
    return true;
}

bool MenuStore::saveFirstState()
{
    if (hasFirstState(savedStates())) {
        return true;
    }
    return saveStateAs(kFirstPrefix + QDateTime::currentDateTimeUtc().toString(kTimeFormat));
}

bool MenuStore::saveState()
{
    QString id = QDateTime::currentDateTimeUtc().toString(kTimeFormat);
    while (QFileInfo::exists(m_states + QLatin1Char('/') + id)) {
        // Two within a millisecond: the next one.
        id = timeOf(id).addMSecs(1).toString(kTimeFormat);
    }
    if (!saveStateAs(id)) {
        return false;
    }
    // Newest first: of two alike the older goes, and is not counted.
    const QList<SavedState> states = savedStates();
    QSet<QByteArray> seen;
    int kept = 0;
    for (const SavedState &state : states) {
        if (state.first) {
            continue;
        }
        const QByteArray print = fingerprintOfState(state.id);
        if (seen.contains(print) || ++kept > kKeptStates) {
            QDir(m_states + QLatin1Char('/') + state.id).removeRecursively();
        }
        seen.insert(print);
    }
    // A state half written when AppGrid ended mid-save: never finished
    // under its unique name, so never named again - gone.
    for (const QString &part : QDir(m_states).entryList({QStringLiteral("*") + kPart}, QDir::Dirs | QDir::NoDotAndDotDot)) {
        QDir(m_states + QLatin1Char('/') + part).removeRecursively();
    }
    return true;
}

bool MenuStore::saveStateBeforeEdit()
{
    // Before AppGrid's first edit ever: the first state, kept for good.
    // Else one before the first edit of a sitting: the last edit a while
    // ago, or the launcher closed since. A mark "from the future" (the
    // clock was set back) ends the sitting too.
    const QDateTime now = QDateTime::currentDateTimeUtc();
    const QFileInfo mark(editPhaseFile());
    const qint64 idle = mark.exists() ? mark.lastModified().msecsTo(now) : -1;
    bool saved = true;
    if (!hasFirstState(savedStates())) {
        saved = saveFirstState();
    } else if (idle < 0 || idle >= kEditPhaseIdleMs) {
        saved = saveState();
    }
    if (saved) {
        markEditPhase(editPhaseFile(), now);
    }
    return saved;
}

bool MenuStore::restoreState(const QString &id)
{
    const QString source = m_states + QLatin1Char('/') + id;
    // Only a state's own name: ".." is a folder too.
    if (!timeOf(id).isValid() || id.contains(QLatin1Char('/')) || !QFileInfo(source).isDir()) {
        return false;
    }
    // Read whole before the menu as it is now is saved: that save prunes the
    // oldest kept state, which may be this one. Neither the menu file's
    // copy nor the mark that there was none: no state, nothing restored.
    const bool hadNoMenu = QFileInfo::exists(source + QLatin1Char('/') + kNoMenu);
    if (!hadNoMenu && !QFileInfo::exists(source + QLatin1Char('/') + kMenuCopy)) {
        return false;
    }
    // The menu as it is now: nothing to restore, and no state to save -
    // done (the first state is listed so, whatever the menu now).
    if (fingerprintOfState(id) == fingerprintNow()) {
        return true;
    }
    const QByteArray menu = hadNoMenu ? QByteArray() : contentOf(source + QLatin1Char('/') + kMenuCopy);
    const QStringList saved = directoryFiles(source + QLatin1Char('/') + kDirectoryCopies);
    QHash<QString, QByteArray> copies;
    for (const QString &name : saved) {
        copies.insert(name, contentOf(source + QLatin1Char('/') + kDirectoryCopies + QLatin1Char('/') + name));
    }
    if (!saveState()) {
        return false;
    }
    for (const QString &name : saved) {
        if (!writeAtomically(m_directories + QLatin1Char('/') + name, copies.value(name))) {
            return false;
        }
    }
    if (hadNoMenu) {
        removeOrSay(m_menuFile);
    } else if (!writeAtomically(m_menuFile, menu)) {
        return false;
    }
    // Made since: a rename's copy goes (a package has one of its name), and
    // a group's file no menu file names any more; others stay.
    const QSet<QString> named = namedDirectories();
    for (const QString &name : directoryFiles(m_directories)) {
        if (saved.contains(name)) {
            continue;
        }
        const bool packaged = QStandardPaths::locateAll(QStandardPaths::GenericDataLocation, QStringLiteral("desktop-directories/") + name).size() > 1;
        if (packaged || !named.contains(name)) {
            removeOrSay(m_directories + QLatin1Char('/') + name);
        }
    }
    // A restore is an edit of the sitting: one more after it saves none.
    markEditPhase(editPhaseFile(), QDateTime::currentDateTimeUtc());
    startRebuild();
    return true;
}

QString MenuStore::menuFile() const
{
    return m_menuFile;
}

QString MenuStore::directoriesFolder() const
{
    return m_directories;
}

std::optional<MenuDocument> MenuStore::read() const
{
    QFile file(m_menuFile);
    if (!file.exists()) {
        return MenuDocument();
    }
    if (!file.open(QIODevice::ReadOnly)) {
        qCWarning(APPGRID) << "menu editing: cannot read" << m_menuFile << file.errorString();
        return std::nullopt;
    }
    const QByteArray content = file.readAll();
    if (content.trimmed().isEmpty()) {
        return MenuDocument();
    }
    auto document = MenuDocument::parse(content);
    if (!document) {
        qCWarning(APPGRID) << "menu editing: not a menu file, left as it is:" << m_menuFile;
    }
    return document;
}

bool MenuStore::edit(const Change &change)
{
    auto current = read();
    if (!current) {
        return false;
    }
    // The change first: one that gives nothing uses no saved state up.
    // The state is the file as it is on disk.
    const auto edited = change(std::move(*current));
    if (!edited || !saveStateBeforeEdit() || !writeAtomically(m_menuFile, edited->serialize())) {
        return false;
    }
    startRebuild();
    return true;
}

QByteArray MenuStore::directoryText(const QByteArray &current, const std::optional<QString> &name, const std::optional<QString> &icon)
{
    QList<QByteArray> lines = current.split('\n');
    if (!lines.isEmpty() && lines.constLast().isEmpty()) {
        lines.removeLast();
    }
    if (groupLine(lines) < 0) {
        lines.prepend("Type=Directory");
        lines.prepend(kGroup);
    }
    // Only the [Desktop Entry] group's keys: another group (a desktop
    // action's, an extension's) may have a Name or an Icon of its own.
    const auto set = [&lines](const QByteArray &key, const QByteArray &value) {
        const QByteArray line = key + '=' + value;
        const qsizetype header = groupLine(lines);
        for (qsizetype i = header + 1, end = groupEnd(lines, header); i < end; ++i) {
            if (keyOf(lines.at(i)) == key) {
                lines[i] = line;
                return;
            }
        }
        lines.insert(header + 1, line);
    };
    // A translation left in place would show instead of the new value.
    const auto dropTranslations = [&lines](const QByteArray &key) {
        const QByteArray localized = key + '[';
        const qsizetype header = groupLine(lines);
        for (qsizetype i = groupEnd(lines, header) - 1; i > header; --i) {
            if (keyOf(lines.at(i)).startsWith(localized)) {
                lines.removeAt(i);
            }
        }
    };
    if (name) {
        dropTranslations("Name");
        set("Name", oneLine(*name));
    }
    if (icon) {
        dropTranslations("Icon");
        set("Icon", oneLine(*icon));
    }
    return lines.join('\n') + '\n';
}

std::optional<QString>
MenuStore::setGroupLook(const QString &path, const QString &directoryFile, const std::optional<QString> &name, const std::optional<QString> &icon)
{
    // The menu file is written after the .directory: one that cannot be
    // written stops the edit before anything is. The state before it is
    // saved before the .directory changes.
    if (!read() || !saveStateBeforeEdit()) {
        return std::nullopt;
    }
    if (directoryFile.isEmpty()) {
        const QString created =
            writeNewDirectory(name.value_or(MenuDocument::normalizedPath(path).section(QLatin1Char('/'), -2, -2)), icon.value_or(QString()));
        const bool named = !created.isEmpty() && edit([&](MenuDocument document) {
            return std::optional(MenuEdits::setDirectory(std::move(document), path, created));
        });
        // The menu file not written: the file goes again, named by nothing.
        if (!named && !created.isEmpty()) {
            removeOrSay(m_directories + QLatin1Char('/') + created);
        }
        return named ? std::optional(created) : std::nullopt;
    }
    // The user's copy if there is one, else the package's.
    const QString local = m_directories + QLatin1Char('/') + directoryFile;
    QString source = local;
    if (!QFileInfo::exists(source)) {
        source = QStandardPaths::locate(QStandardPaths::GenericDataLocation, QStringLiteral("desktop-directories/") + directoryFile);
    }
    QByteArray current;
    if (QFile file(source); !source.isEmpty() && file.open(QIODevice::ReadOnly)) {
        current = file.readAll();
    }
    const bool hadCopy = source == local;
    if (!writeAtomically(local, directoryText(current, name, icon))) {
        return std::nullopt;
    }
    // KSycoca sees the change by the menu file only: written again as it is.
    const bool seen = edit([](MenuDocument document) {
        return std::optional(std::move(document));
    });
    // Not written: the .directory back as it was - no change on disk that
    // KSycoca is never told of.
    if (!seen) {
        if (hadCopy) {
            writeAtomically(local, current);
        } else {
            removeOrSay(local);
        }
    }
    return seen ? std::optional(directoryFile) : std::nullopt;
}

bool MenuStore::restoreGroup(const QString &path, const QString &directoryFile, bool shared)
{
    if (!read() || !saveStateBeforeEdit()) {
        return false;
    }
    const bool fileOfItsOwn = !directoryFile.isEmpty() && !directoryFile.contains(QLatin1Char('/'));
    const bool packaged =
        fileOfItsOwn && QStandardPaths::locateAll(QStandardPaths::GenericDataLocation, QStringLiteral("desktop-directories/") + directoryFile).size() > 1;
    // The user's copy of a package's file goes - unless other groups name
    // it too: theirs stays. One of a group made in AppGrid or the Menu
    // Editor stays (it has no package's to fall back to). Removed before
    // the menu file is written (KSycoca sees the change by that alone),
    // and put back when it is not.
    const QString userCopy = m_directories + QLatin1Char('/') + directoryFile;
    const QByteArray removed = packaged && !shared ? contentOf(userCopy) : QByteArray();
    const bool removing = packaged && !shared && QFileInfo::exists(userCopy);
    if (removing) {
        removeOrSay(userCopy);
    }
    const bool restored = edit([&path](MenuDocument document) {
        return std::optional(MenuEdits::restoreDefault(std::move(document), path));
    });
    if (!restored && removing) {
        writeAtomically(userCopy, removed);
    }
    // A copy setGroupLookApart made, no menu names any more, goes; a group
    // made in AppGrid or the Menu Editor keeps its file.
    const QString local = m_directories + QLatin1Char('/') + directoryFile;
    if (restored && fileOfItsOwn && !packaged && contentOf(local).contains(kCopyOf) && !namedDirectories().contains(directoryFile)) {
        removeOrSay(local);
    }
    return restored;
}

QString MenuStore::writeNewDirectory(const QString &name, const QString &icon)
{
    // The state before the group is saved before its file is written: a
    // restore then leaves the file no menu names.
    if (!read() || !saveStateBeforeEdit()) {
        return {};
    }
    const QString file = freeDirectoryFile(name);
    const QByteArray text = directoryText(QByteArray(), name, icon.isEmpty() ? std::nullopt : std::optional(icon));
    return writeAtomically(m_directories + QLatin1Char('/') + file, text) ? file : QString();
}

QString MenuStore::freeDirectoryFile(const QString &name)
{
    // A file's name, not its text (oneLine): a backslash stays one.
    QString base = name.simplified();
    base.replace(QLatin1Char('/'), QLatin1Char('-'));
    if (base.isEmpty()) {
        base = QStringLiteral("Group");
    }
    QString file = base + QStringLiteral(".directory");
    for (int n = 2; !QStandardPaths::locate(QStandardPaths::GenericDataLocation, QStringLiteral("desktop-directories/") + file).isEmpty(); ++n) {
        file = base + QLatin1Char('-') + QString::number(n) + QStringLiteral(".directory");
    }
    return file;
}

QString MenuStore::setGroupLookApart(const QString &path, const QString &directoryFile, const std::optional<QString> &name, const std::optional<QString> &icon)
{
    if (directoryFile.contains(QLatin1Char('/')) || !read() || !saveStateBeforeEdit()) {
        return {};
    }
    // The shared file's text - the user's copy if there is one, else the
    // package's - so what is not changed (the translations of an
    // unrenamed one) stays as it is shown.
    QString source = m_directories + QLatin1Char('/') + directoryFile;
    if (!QFileInfo::exists(source)) {
        source = QStandardPaths::locate(QStandardPaths::GenericDataLocation, QStringLiteral("desktop-directories/") + directoryFile);
    }
    QByteArray current;
    if (QFile file(source); !source.isEmpty() && file.open(QIODevice::ReadOnly)) {
        current = file.readAll();
    }
    // Named for where it is: "Graphics-More.directory"; marked as the copy
    // it is, which a restore takes away again.
    QString own = freeDirectoryFile(MenuDocument::normalizedPath(path).chopped(1));
    QByteArray text = directoryText(current, name, icon);
    text += kCopyOf + directoryFile.toUtf8() + '\n';
    if (!writeAtomically(m_directories + QLatin1Char('/') + own, text)) {
        return {};
    }
    const bool written = edit([&](MenuDocument document) {
        return std::optional(MenuEdits::setDirectory(std::move(document), path, own));
    });
    if (!written) {
        QFile::remove(m_directories + QLatin1Char('/') + own);
        return {};
    }
    return own;
}
