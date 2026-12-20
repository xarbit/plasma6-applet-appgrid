/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include <KService>
#include <QObject>

#include <QPointer>
#include <QStringList>
#include <QUrl>
#include <QVariantList>
#include <QVariantMap>
#include <functional>

namespace AppGrid
{
/** Keys for reading the Plasma shell layout (which desktops/containments exist).
 *  Used to tell whether a Folder View desktop is present to show a dropped
 *  .desktop launcher. */
namespace ShellLayout
{
inline constexpr QLatin1String AppletsConfig{"plasma-org.kde.plasma.desktop-appletsrc"};
inline constexpr QLatin1String ContainmentsGroup{"Containments"};
inline constexpr QLatin1String PluginKey{"plugin"};
inline constexpr QLatin1String FolderViewPlugin{"org.kde.plasma.folder"};
}
}

namespace KIO
{
class ListJob;
}

/**
 * @brief The launcher's actions on the rest of the system.
 *
 * Commands from the prefix modes (in a terminal or detached), dropping a
 * launcher on the desktop, managing an app in Discover, listing a directory
 * for the file prefix, and the system info for bug reports. Stateless; the
 * controller exposes one instance to QML.
 */
class SystemActions : public QObject
{
    Q_OBJECT

public:
    /** What opens an app in Discover - looked up, then started; a test
     *  records it instead (as LaunchService's Starter). */
    using DiscoverOpener = std::function<void(const KService::Ptr &service, QObject *context)>;

    explicit SystemActions(QObject *parent = nullptr);
    explicit SystemActions(DiscoverOpener opener, QObject *parent = nullptr);

    /** Run @p command in the user's terminal emulator with @p shell (one of
     *  /etc/shells, else /bin/sh); the terminal stays open afterwards. */
    /** Put @p text on the clipboard - the framework's, not a hidden text
     *  field's select-and-copy (review 2026-12-14 second round, Z4-GLM). */
    Q_INVOKABLE void copyText(const QString &text);
    Q_INVOKABLE void runInTerminal(const QString &command, const QString &shell = QString());
    /** Run @p command with @p shell, without a terminal. */
    Q_INVOKABLE void runCommand(const QString &command, const QString &shell = QString());
    /** The installed shells listed in /etc/shells. */
    [[nodiscard]] Q_INVOKABLE QStringList availableShells() const;

    /** Drop @p desktopFile (an absolute .desktop path) on the desktop, as
     *  Folder View does for an app drag. */
    Q_INVOKABLE void addToDesktop(const QString &desktopFile);
    /** True if a Folder View desktop exists to show a dropped launcher. */
    [[nodiscard]] Q_INVOKABLE bool canAddToDesktop() const;

    /** True if @p desktopFile is on the desktop already (a launcher of that
     *  name in the XDG Desktop directory): the menu then offers no "Add to
     *  Desktop" that would do nothing (review 2026-12-13, D13-DS). */
    [[nodiscard]] Q_INVOKABLE bool isOnDesktop(const QString &desktopFile) const;

    /** True if KDE Discover is installed and switched on (General -
     *  Features): off, nothing of Discover's - not even this lookup, nor
     *  AppStream's catalogue - is asked for. */
    [[nodiscard]] bool isDiscoverAvailable() const;
    void setDiscoverEnabled(bool enabled);
    /** True if a Discover backend owns the installed copy of @p storageId. */
    [[nodiscard]] Q_INVOKABLE bool canManageInDiscover(const QString &storageId) const;
    /** Open Discover on the app @p storageId. */
    Q_INVOKABLE void openInDiscover(const QString &storageId);

    /** Start listing the directory the file browser's @p path names; the
     *  result arrives as directoryListed(path, entries) with entries of
     *  {name, path, isDir, icon}. Listed through KIO, so a slow or hung
     *  mount never blocks the GUI thread; a new request cancels the
     *  previous one. A path that is not a directory is listed as its parent
     *  with the last component as a name filter. */
    Q_INVOKABLE void requestDirectoryListing(const QString &path);

    /** Open the file at @p path with its default app, through KIO: startup
     *  feedback, the Wayland activation token, and KIO's dialog if it
     *  fails - not Qt.openUrlExternally's silent failure (review 2026-12-13,
     *  F11-GLM). */
    Q_INVOKABLE void openFile(const QString &path);
    /** Open the web page @p url in the user's browser, the same way. Only
     *  http(s): any other scheme is refused. */
    Q_INVOKABLE void openWebPage(const QUrl &url);

    /** System and environment info for bug reports. @p variant labels the
     *  form factor (Center, Panel or Standalone). */
    [[nodiscard]] Q_INVOKABLE QVariantMap systemInfo(const QString &variant) const;

Q_SIGNALS:
    /** Answer to requestDirectoryListing(@p path). */
    void directoryListed(const QString &path, const QVariantList &entries);

private:
    DiscoverOpener m_openDiscover;
    bool m_discoverEnabled = true;
    void startDirectoryListing(const QString &path, const QString &dir, const QString &filter, bool fallBackToParent);

    // The file browser's listing in flight; killed when a newer one starts.
    QPointer<KIO::ListJob> m_listJob;
};
