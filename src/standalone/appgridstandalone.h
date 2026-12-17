/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include <QList>
#include <QObject>

#include <QString>
#include <QStringList>
#include <functional>

/**
 * @brief Single-instance D-Bus surface for the standalone `appgrid` executable.
 *
 * Registered on the session bus at service `dev.xarbit.appgrid`, object
 * `/Standalone`. A second invocation of the binary finds the service already
 * taken, forwards its request (Toggle, ToggleCompact or Configure, with the
 * widget's id) to the running instance and exits — so the daemon
 * behaves like KRunner (one process, toggled by a shortcut/launcher). The
 * Show/Hide/Toggle slots are exported as D-Bus methods and also emit the
 * matching Qt signals the QML entry connects to.
 */
class AppGridStandalone : public QObject
{
    Q_OBJECT

public:
    explicit AppGridStandalone(QObject *parent = nullptr);

    static QString serviceName();
    static QString objectPath();

    /** True if registration succeeded (we are the primary instance). */
    bool registerService();

    /** Hold the window requests (Show, Hide, Toggle, ToggleCompact, Configure)
     *  that arrive before the QML that acts on them exists: D-Bus activation
     *  delivers the activating call as soon as the name is taken.
     *  releaseRequests() sends them, in order; from then on they go at once. */
    void holdRequests();

    /**
     * Whether this daemon is stale: a package upgrade replaced its binary
     * (it runs on the deleted file) and installed another build. A daemon
     * run from a build tree is not, whatever is installed: its binary is
     * still there. StandaloneClient holds the daemon to the installed
     * build as well, by its own rule; its header says why there are two.
     */
    [[nodiscard]] static bool isStale(bool binaryReplaced, const QString &ownBuild, const QString &installedBuild);
    /** Whether the binary a process runs (its /proc/<pid>/exe link, @p
     *  exeLink) was replaced or removed since it started. */
    [[nodiscard]] static bool executableReplaced(const QString &exeLink = QStringLiteral("/proc/self/exe"));
    /** For tests: what tells this daemon it is stale, and what starts the
     *  installed build with the launch flags. */
    void setHandOver(std::function<bool()> stale, std::function<void(const QStringList &)> launch);
    void releaseRequests();

    /** Ask the daemon holding the bus name to quit, by its unique name:
     *  `--replace` takes over from it. */
    static void askRunningInstanceToQuit();

    /** Ask an already-running primary instance to toggle its window. @p plasmoidId
     *  is the center plasmoid that opened the launcher (empty for a terminal
     *  launch), which becomes the owner the settings button rows edit. */
    static void callToggleOnRunningInstance(const QString &plasmoidId = QString());

    /** Ask an already-running primary instance to toggle in compact mode (the
     *  global "Open in Compact Mode" shortcut re-launching `appgrid --compact`). */
    static void callToggleCompactOnRunningInstance(const QString &plasmoidId = QString());

    /** Ask an already-running primary instance to open its config window. */
    static void callConfigureOnRunningInstance(const QString &plasmoidId = QString());

    /** Open the daemon's own settings window in-process (the launcher's Settings
     *  action), keeping the current owner plasmoid — not a D-Bus entry point. */
    Q_INVOKABLE void openSettings();

    // dev.xarbit.appgrid.Standalone (src/dbus), exported through StandaloneAdaptor.
    void Show();
    void Hide();
    /** @p plasmoidId — the center plasmoid that owns this launcher session
     *  (empty for a terminal launch), so the settings button rows edit it. */
    void ToggleFor(const QString &plasmoidId);
    void ToggleCompactFor(const QString &plasmoidId);
    /** Open the settings window from a specific center plasmoid's "Configure
     *  Launcher" (@p plasmoidId; empty clears the owner). */
    void ConfigureFor(const QString &plasmoidId);
    // The same without an owner plasmoid (scripts, a terminal).
    void Toggle()
    {
        ToggleFor(QString());
    }
    void ToggleCompact()
    {
        ToggleCompactFor(QString());
    }
    void Configure()
    {
        ConfigureFor(QString());
    }
    /** Version of this daemon, for people and scripts. */
    [[nodiscard]] QString Version() const;
    /** This daemon's build: version and build time. The plasmoid holds it to
     *  the installed build's and replaces a daemon that differs. */
    [[nodiscard]] QString BuildId() const;
    /** Quit the daemon (so a freshly-installed build can take its place). */
    void Quit();

Q_SIGNALS:
    void showRequested();
    void hideRequested();
    void toggleRequested(const QString &plasmoidId);
    void toggleCompactRequested(const QString &plasmoidId);
    void configureRequested(const QString &plasmoidId);
    /** The launcher's own Settings action — open the window, keep the owner. */
    void openSettingsRequested();
    void quitRequested();

private:
    // The D-Bus object is exported (registerService() retries).
    bool m_exported = false;
    bool m_holding = false;
    QList<std::function<void()>> m_held;
    // Emit now, or keep it for releaseRequests().
    void request(std::function<void()> emitIt);
    // Stale (an upgrade replaced it): the request goes to the installed
    // build, started with --replace and @p flags, and this one quits. Before,
    // a stale daemon stayed until plasmashell - itself still the old build -
    // noticed, which it could not (QA 2026-12-14, QA4).
    bool handedOver(const QStringList &flags);
    std::function<bool()> m_stale;
    std::function<void(const QStringList &)> m_launch;
};
