/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "menustore.h"

#include "appgrid_debug.h"
#include "menuedits.h"

#include <KSycoca>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QStandardPaths>

namespace
{
// KSycoca checks the folders' times at most every ~1.5 s; asked again after.
constexpr int kRecheckMs = 2000;

const QByteArray kGroup = "[Desktop Entry]";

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
{
    m_recheck.setSingleShot(true);
    m_recheck.setInterval(kRecheckMs);
    connect(&m_recheck, &QTimer::timeout, this, [] {
        KSycoca::self()->ensureCacheValid();
    });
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

void MenuStore::askKSycoca()
{
    KSycoca::self()->ensureCacheValid();
    m_recheck.start();
}

bool MenuStore::edit(const Change &change)
{
    auto current = read();
    if (!current) {
        return false;
    }
    const auto edited = change(std::move(*current));
    if (!edited || !writeAtomically(m_menuFile, edited->serialize())) {
        return false;
    }
    askKSycoca();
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
    const auto set = [&lines](const QByteArray &key, const QByteArray &value) {
        const QByteArray line = key + '=' + value;
        for (QByteArray &each : lines) {
            if (keyOf(each) == key) {
                each = line;
                return;
            }
        }
        lines.insert(groupLine(lines) + 1, line);
    };
    if (name) {
        lines.removeIf([](const QByteArray &line) {
            return keyOf(line).startsWith("Name[");
        });
        set("Name", oneLine(*name));
    }
    if (icon) {
        set("Icon", oneLine(*icon));
    }
    return lines.join('\n') + '\n';
}

bool MenuStore::setGroupLook(const QString &path, const QString &directoryFile, const std::optional<QString> &name, const std::optional<QString> &icon)
{
    // The menu file is written after the .directory: one that cannot be
    // written stops the edit before anything is.
    if (!read()) {
        return false;
    }
    if (directoryFile.isEmpty()) {
        const QString created =
            writeNewDirectory(name.value_or(MenuDocument::normalizedPath(path).section(QLatin1Char('/'), -2, -2)), icon.value_or(QString()));
        return !created.isEmpty() && edit([&](MenuDocument document) {
            return std::optional(MenuEdits::setDirectory(std::move(document), path, created));
        });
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
    if (!writeAtomically(local, directoryText(current, name, icon))) {
        return false;
    }
    // KSycoca sees the change by the menu file only: written again as it is.
    return edit([](MenuDocument document) {
        return std::optional(std::move(document));
    });
}

QString MenuStore::writeNewDirectory(const QString &name, const QString &icon)
{
    QString base = QString::fromUtf8(oneLine(name));
    base.replace(QLatin1Char('/'), QLatin1Char('-'));
    if (base.isEmpty()) {
        base = QStringLiteral("Group");
    }
    QString file = base + QStringLiteral(".directory");
    for (int n = 2; !QStandardPaths::locate(QStandardPaths::GenericDataLocation, QStringLiteral("desktop-directories/") + file).isEmpty(); ++n) {
        file = base + QLatin1Char('-') + QString::number(n) + QStringLiteral(".directory");
    }
    const QByteArray text = directoryText(QByteArray(), name, icon.isEmpty() ? std::nullopt : std::optional(icon));
    return writeAtomically(m_directories + QLatin1Char('/') + file, text) ? file : QString();
}
