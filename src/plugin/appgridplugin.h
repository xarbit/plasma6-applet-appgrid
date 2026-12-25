/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include <Plasma/Applet>
#include <QTimer>
#include <QVariantMap>

#include "core/appgridcontroller.h"
#include "system/standaloneclient.h"

class AppGridPlasmoidService;
class SharedSettings;

/**
 * @brief Main Plasma applet plugin for the AppGrid application launcher.
 *
 * Thin Plasma::Applet that owns an AppGridController and exposes it (the
 * `controller` property). Both plasmoid variants drive GridPanel through that
 * controller — the same object the standalone `appgrid` executable injects — so
 * there is one implementation of the launcher surface, no per-variant forwarding.
 *
 * The applet adds only the pieces that genuinely need a live applet + corona:
 * the activation-inversion that
 * suppresses the native popup in custom-window mode, the in-process Task Manager
 * pin (it marks the controller and runs the pin from QML), the containment's
 * screen for "open on the panel's screen", the panel-button appearance helper,
 * and the one-shot config / launch-state migrations.
 */
struct WidgetSettings;

class AppGridPlugin : public Plasma::Applet
{
    Q_OBJECT
    Q_PROPERTY(AppGridController *controller READ controller CONSTANT)
    Q_PROPERTY(QObject *launcherConfig READ launcherConfig CONSTANT)

public:
    /** Which widget this is, fixed when it is built (review 2026-12-14,
     *  R4-DS (D): it was a flag the Panel subclass set after the base
     *  constructor, read as two different facts). */
    enum class Variant {
        Center, // opens the daemon's window
        Panel, // Plasma's own popup
    };

    AppGridPlugin(QObject *parent, const KPluginMetaData &data, const QVariantList &args, Variant variant = Variant::Center);
    ~AppGridPlugin() override;

    /** The launcher controller QML drives (models + every Q_INVOKABLE), created
     *  on first use. Only the panel variant hosts the launcher and so reads it;
     *  the center variant never does, which keeps the app scan, KRunner, KAStats
     *  and the launch-state store out of plasmashell for it. The applet pins the
     *  Task Manager in-process, so it marks the controller when creating it. */
    [[nodiscard]] AppGridController *controller();

    /** The launcher's settings, shared with the daemon (appgridrc, followed
     *  live), created on first use: the panel variant's launcher reads them so
     *  both launchers look the same; the settings window edits them. */
    [[nodiscard]] QObject *launcherConfig();

    /** Name of the screen this applet's containment (the panel) is on — the
     *  daemon's "open on the panel's screen" target. Empty if unknown. */
    [[nodiscard]] QString panelScreenName();

    /** The task manager a pin goes to: the one on this widget's panel, else
     *  one on its screen, else any (a dock apart from the bar). Its
     *  item, for Kicker's addLauncher, which only looks in the panel of the
     *  item it is given. Null if there is none. */
    [[nodiscard]] Q_INVOKABLE QObject *taskManagerItem() const;

    /** The Panel widget (Plasma's popup), not the center one (the daemon's
     *  window). */
    [[nodiscard]] bool isPanelVariant() const
    {
        return m_variant == Variant::Panel;
    }

    /** Toggle the standalone `appgrid` daemon's window, launching the daemon if
     *  it is not yet running. The center variant routes its activation here so
     *  the launcher window is the separate-process one KWin can animate with any
     *  window open/close effect, like KRunner. */
    Q_INVOKABLE void toggleStandaloneWindow();

    /** Open the settings window, in a process of its own: no daemon needed
     *  (SettingsProcess). Wired to the panel icon's "Configure AppGrid…". */
    Q_INVOKABLE void configureStandaloneWindow();
    /** A Launcher widget's daemon, started ahead of its first opening
     *  (StandaloneClient::prewarm), unless Ready at login says never. */
    void prewarmDaemon();
    /** The panel popup opened (@p shown) or closed: closed a while, what
     *  the session freed goes back to the system (MemoryTrim) - the
     *  daemon's trim after its window hid, here in plasmashell. Reopened
     *  in time, nothing: a quick reopen pays nothing. */
    Q_INVOKABLE void popupShown(bool shown);

    /** One-shot, the first time any applet runs 2.0: move this applet's 1.9
     *  config out - the settings and hidden apps into appgridrc
     *  (AppletMigration; the usage is KActivities', #242). After this the
     *  shared files are what counts; the applet config is no longer read. */
    Q_INVOKABLE void migrateConfigToStandalone();

    /** The panel button (icon, customButtonImage, useCustomButtonImage,
     *  menuLabel) as the applet's config holds it, for the daemon's settings
     *  window (over D-Bus). */
    [[nodiscard]] QVariantMap buttonAppearance() const;
    /** Apply what the settings window changed: the button, into the
     *  applet's config (Plasmoid.configuration follows), and the shortcut. */
    void applyWidgetSettings(const WidgetSettings &settings);

Q_SIGNALS:

    /** Pin @p desktopFile to the Task Manager, which needs this live applet's
     *  corona: requested by the daemon over D-Bus, or by the panel variant's own
     *  context menu (through the controller). TaskManagerPinner runs it. */
    void addToTaskManagerRequested(const QString &desktopFile);

private:
    const Variant m_variant;

    // Export this applet on the session bus so the standalone daemon can
    // delegate the in-process Task Manager pin to it and edit its button.
    void registerPlasmoidService();
    // Point Plasma's "Configure AppGrid…" at the launcher's settings window.
    void openSettingsFromConfigure();

    AppGridController *m_controller = nullptr; // see controller()
    SharedSettings *m_sharedSettings = nullptr; // see launcherConfig()
    AppGridPlasmoidService *m_plasmoidService = nullptr;
    // Reaches the standalone daemon (center variant).
    StandaloneClient m_standalone;
    // The trim a while after the popup closed (popupShown).
    QTimer m_trimAfterClose;
};
