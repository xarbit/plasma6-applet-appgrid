/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "system/systemactions.h"

#include <QClipboard>
#include <QGuiApplication>

#include "appgrid_debug.h"

#include "apps/appresolver.h"
#include "apps/installsource.h"
#include "system/applauncher.h"
#include "system/appstreamresolver.h"
#include "system/discoverbackends.h"
#include "system/localsystem.h"

#include <KConfigGroup>
#include <KIO/CommandLauncherJob>
#include <KIO/ListJob>
#include <KLocalizedString>
#include <KOSRelease>
#include <KService>
#include <KSharedConfig>
#include <KShell>
#include <KTerminalLauncherJob>
#include <KWindowSystem>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QScreen>
#include <QStandardPaths>
#include <QUrl>

#include <kcoreaddons_version.h>
#include <memory>
#include <plasma_version.h>

namespace
{
// The Discover backend (PackageKit / Flatpak / Snap) owning the installed copy
// of @p service, or empty if unknown. The installed copy — not the AppStream
// id — identifies the source, since one component can ship from several
// backends.
QString discoverBackendFor(const KService::Ptr &service)
{
    return DiscoverBackends::forInstallSource(InstallSource::of(service));
}

// Open Discover on @p appId, the AppStream component of @p service; with no
// id, search Discover for the app's name so the action is never dead.
void launchDiscoverFor(const KService::Ptr &service, const QString &appId)
{
    if (appId.isEmpty()) {
        AppLauncher::start(new KIO::CommandLauncherJob(QStringLiteral("plasma-discover"), {QStringLiteral("--search"), service->name()}));
        return;
    }
    const QString backend = discoverBackendFor(service);
    // Target the backend that owns the installed copy so a multi-source app
    // (e.g. Flatpak + distro) opens the right version instead of Discover's
    // first match. CommandLauncherJob is KDE's launcher wrapper — carries the
    // desktop activation token + startup notification. Fall back to the bare
    // URL when the backend is unknown.
    if (!backend.isEmpty()) {
        // Discover's --backends identifies a backend by its plugin name, which
        // carries the -backend suffix (see `plasma-discover --listbackends`).
        const QString discoverBackend = backend + QStringLiteral("-backend");
        AppLauncher::start(new KIO::CommandLauncherJob(
            QStringLiteral("plasma-discover"),
            {QStringLiteral("--backends"), discoverBackend, QStringLiteral("--application"), QStringLiteral("appstream://") + appId}));
    } else {
        AppLauncher::open(QUrl(QStringLiteral("appstream://") + appId));
    }
}

// Validate that the given shell path is listed in /etc/shells.
// Falls back to /bin/sh if empty or not found.
QString validatedShell(const QString &shell)
{
    if (shell.isEmpty()) {
        return QStringLiteral("/bin/sh");
    }
    QFile file(QStringLiteral("/etc/shells"));
    const QString contents = file.open(QIODevice::ReadOnly | QIODevice::Text) ? QString::fromUtf8(file.readAll()) : QString();
    const QString admitted = LocalSystem::admittedShell(shell, contents);
    if (admitted != shell) {
        qCWarning(APPGRID) << "shell not in /etc/shells, falling back to /bin/sh:" << shell;
    }
    return admitted;
}
}

namespace
{
// X-AppStream-Component wins if the .desktop declares one. Otherwise ask
// the AppStream pool, off the GUI thread: cold, or while AppStream rebuilds
// its cache, the load takes seconds, and in the Panel variant this runs in
// plasmashell. Discover opens when the id is known.
void lookUpAndOpenInDiscover(const KService::Ptr &service, QObject *context)
{
    const QString declared = AppStreamResolver::declaredComponent(*service);
    if (!declared.isEmpty()) {
        launchDiscoverFor(service, declared);
        return;
    }
    AppStreamResolver::resolveAsync(service->desktopEntryName() + QLatin1String(".desktop"), context, [service](const QString &appId) {
        launchDiscoverFor(service, appId);
    });
}
}

SystemActions::SystemActions(QObject *parent)
    : SystemActions(lookUpAndOpenInDiscover, parent)
{
}

SystemActions::SystemActions(DiscoverOpener opener, QObject *parent)
    : QObject(parent)
    , m_openDiscover(std::move(opener))
{
}

void SystemActions::copyText(const QString &text)
{
    QGuiApplication::clipboard()->setText(text);
}

void SystemActions::addToDesktop(const QString &desktopFile)
{
    if (desktopFile.isEmpty()) {
        return;
    }
    // The default Plasma desktop is Folder View, which shows the XDG Desktop
    // directory: drop a copy of the .desktop there (what Folder View does on an
    // app drag), marked executable so Plasma trusts it as a launcher. (Kicker
    // adds an org.kde.plasma.icon widget instead, but that resolves its .desktop
    // asynchronously and can't be driven reliably from out of process.)
    const QString desktopDir = QStandardPaths::writableLocation(QStandardPaths::DesktopLocation);
    if (desktopDir.isEmpty()) {
        return;
    }
    QDir().mkpath(desktopDir);
    const QString dest = desktopDir + QLatin1Char('/') + QFileInfo(desktopFile).fileName();
    // Already there: the app is on the desktop, maybe as the user's own edited
    // copy - never delete it to put ours back.
    if (QFileInfo::exists(dest)) {
        return;
    }
    if (!QFile::copy(desktopFile, dest)) {
        qCWarning(APPGRID) << "could not add" << desktopFile << "to the desktop: copying to" << dest << "failed";
        return;
    }
    QFile::setPermissions(dest,
                          QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner | QFileDevice::ReadGroup | QFileDevice::ExeGroup
                              | QFileDevice::ReadOther | QFileDevice::ExeOther);
}

bool SystemActions::isOnDesktop(const QString &desktopFile) const
{
    const QString desktopDir = QStandardPaths::writableLocation(QStandardPaths::DesktopLocation);
    return !desktopFile.isEmpty() && !desktopDir.isEmpty() && QFileInfo::exists(desktopDir + QLatin1Char('/') + QFileInfo(desktopFile).fileName());
}

bool SystemActions::canAddToDesktop() const
{
    // A Folder View desktop is the only containment that shows the XDG Desktop
    // directory we drop into. Read the shell layout for one (live changes are
    // rare; the menu re-checks on each open).
    const KSharedConfig::Ptr cfg = KSharedConfig::openConfig(AppGrid::ShellLayout::AppletsConfig);
    const KConfigGroup containments = cfg->group(AppGrid::ShellLayout::ContainmentsGroup);
    const auto ids = containments.groupList();
    for (const QString &id : ids) {
        if (containments.group(id).readEntry(AppGrid::ShellLayout::PluginKey) == AppGrid::ShellLayout::FolderViewPlugin) {
            return true;
        }
    }
    return false;
}

void SystemActions::runInTerminal(const QString &command, const QString &shell)
{
    if (command.trimmed().isEmpty()) {
        return;
    }

    const QString sh = validatedShell(shell);

    // Wrap the command so the terminal stays open after it finishes. The
    // prompt and the command go in as arguments, so neither a translation
    // nor what was typed can break the wrapper.
    const QString prompt = i18nc("@info shown in a terminal after a command finished", "[Press Enter to close]");
    const QString wrapped = KShell::joinArgs(LocalSystem::terminalArgs(sh, command, prompt));

    AppLauncher::start(new KTerminalLauncherJob(wrapped));
}

void SystemActions::runCommand(const QString &command, const QString &shell)
{
    if (command.trimmed().isEmpty()) {
        return;
    }

    const QString sh = validatedShell(shell);
    AppLauncher::start(new KIO::CommandLauncherJob(sh, {QStringLiteral("-c"), command}));
}

QStringList SystemActions::availableShells() const
{
    QFile file(QStringLiteral("/etc/shells"));
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return {};
    }
    const QString contents = QString::fromUtf8(file.readAll());

    QStringList shells;
    const auto candidates = LocalSystem::parseShells(contents);
    for (const QString &shell : candidates) {
        if (QFile::exists(shell)) {
            shells.append(shell);
        }
    }
    return shells;
}

bool SystemActions::isDiscoverAvailable() const
{
    return m_discoverEnabled && static_cast<bool>(KService::serviceByDesktopName(QStringLiteral("org.kde.discover")));
}

void SystemActions::setDiscoverEnabled(bool enabled)
{
    m_discoverEnabled = enabled;
}

bool SystemActions::canManageInDiscover(const QString &storageId) const
{
    if (storageId.isEmpty() || !isDiscoverAvailable()) {
        return false;
    }
    const KService::Ptr service = AppResolver::serviceOf(storageId);
    if (!service) {
        return false;
    }

    // Gate on the Discover backend owning the installed copy (PackageKit / Flatpak
    // / Snap) — a cheap, pool-free check off the installed .desktop path, which
    // pins the source better than the AppStream id (one component can ship from
    // several backends). The AppStream pool is NOT touched here: the id is resolved
    // only when the user actually clicks the action (openInDiscover), the way
    // Kickoff defers its pool load. So a right-click never maps the metadata.
    const QString backend = discoverBackendFor(service);
    return !backend.isEmpty() && DiscoverBackends::isBackendInstalled(backend);
}

void SystemActions::openInDiscover(const QString &storageId)
{
    if (storageId.isEmpty() || !isDiscoverAvailable()) {
        return;
    }
    const KService::Ptr service = AppResolver::serviceOf(storageId);
    if (!service) {
        return;
    }
    m_openDiscover(service, this);
}

void SystemActions::openFile(const QString &path)
{
    if (!path.isEmpty()) {
        AppLauncher::open(QUrl::fromLocalFile(path));
    }
}

void SystemActions::openWebPage(const QUrl &url)
{
    if (url.scheme() == QLatin1String("https") || url.scheme() == QLatin1String("http")) {
        AppLauncher::open(url);
    }
}

void SystemActions::requestDirectoryListing(const QString &path)
{
    if (m_listJob) {
        m_listJob->kill(); // quietly: no result signal for the stale request
    }
    const QString expanded = LocalSystem::expandTilde(path);
    if (!QDir::isAbsolutePath(expanded)) {
        Q_EMIT directoryListed(path, {});
        return;
    }
    startDirectoryListing(path, expanded, QString(), true);
}

void SystemActions::startDirectoryListing(const QString &path, const QString &dir, const QString &filter, bool fallBackToParent)
{
    // KIO lists in a kioworker process: a stat() or readdir() that hangs on a
    // dead network mount blocks the worker, not the GUI thread.
    auto *job = KIO::listDir(QUrl::fromLocalFile(dir), KIO::HideProgressInfo);
    m_listJob = job;
    auto entries = std::make_shared<QList<LocalSystem::ListingEntry>>();
    connect(job, &KIO::ListJob::entries, this, [entries](KIO::Job *, const KIO::UDSEntryList &list) {
        for (const auto &entry : list) {
            entries->append({entry.stringValue(KIO::UDSEntry::UDS_NAME), entry.isDir()});
        }
    });
    connect(job, &KJob::result, this, [this, path, dir, filter, fallBackToParent, entries](KJob *finished) {
        if (finished->error() != KJob::NoError) {
            if (fallBackToParent) {
                const auto target = LocalSystem::parentListingTarget(dir);
                startDirectoryListing(path, target.dir, target.filter, false);
            } else {
                Q_EMIT directoryListed(path, {});
            }
            return;
        }
        Q_EMIT directoryListed(path, LocalSystem::shapeListing(*entries, dir, filter));
    });
}

QVariantMap SystemActions::systemInfo(const QString &variant) const
{
    QVariantMap info;
    // APPGRID_VERSION carries the dev-suffix on local builds; metadata.json's
    // version doesn't, so prefer the bake-in to reflect the running binary.
    info[QStringLiteral("appgridVersion")] = QString::fromUtf8(APPGRID_VERSION);
    info[QStringLiteral("plasmaVersion")] = QStringLiteral(PLASMA_VERSION_STRING);
    info[QStringLiteral("kfVersion")] = QStringLiteral(KCOREADDONS_VERSION_STRING);
    info[QStringLiteral("qtVersion")] = QString::fromLatin1(qVersion());
    // What runs, not what is supported (Wayland only): a report from an X11
    // session says so.
    info[QStringLiteral("sessionType")] = KWindowSystem::isPlatformWayland() ? QStringLiteral("Wayland") : QStringLiteral("X11");
    info[QStringLiteral("variant")] = variant;
#ifdef APPGRID_UNIVERSAL_BUILD
    info[QStringLiteral("installType")] = QStringLiteral("Universal package");
#else
    info[QStringLiteral("installType")] = QStringLiteral("Distribution package");
#endif

    const QString os = KOSRelease().prettyName();
    if (!os.isEmpty()) {
        info[QStringLiteral("os")] = os;
    }

    // Screen info
    const auto screens = QGuiApplication::screens();
    QStringList screenList;
    for (auto *screen : screens) {
        auto geo = screen->geometry();
        screenList.append(QStringLiteral("%1 (%2x%3 @ %4x)").arg(screen->name()).arg(geo.width()).arg(geo.height()).arg(screen->devicePixelRatio()));
    }
    info[QStringLiteral("screens")] = screenList.join(QStringLiteral(", "));

    return info;
}
