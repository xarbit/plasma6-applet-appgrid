/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include "system/buspresence.h"

#include <QKeySequence>
#include <QObject>
#include <QVariantMap>

/**
 * @brief What the launcher asks of an AppGrid plasmoid.
 *
 * Pinning to the Task Manager needs a live applet and corona. Hosted by an
 * applet (setInProcessPin) the pin goes back to that applet's QML through
 * addToTaskManagerRequested; the standalone daemon has neither, so it asks a
 * plasmoid (either variant) over dev.xarbit.appgrid.Plasmoid instead.
 *
 * The settings window also edits the target widget - the one it was
 * opened from: its widget settings are its panel button (#191) and its
 * activation shortcut, and it reports which variant it is.
 */
class PlasmoidClient : public QObject
{
    Q_OBJECT
    /** The target widget is a Panel widget: its popup ignores the launcher
     *  window's screen, vertical position and compact mode.
     *  Known once its widget settings arrived; false until then. */
    Q_PROPERTY(bool targetWidgetIsPanel READ targetWidgetIsPanel NOTIFY widgetSettingsChanged)
    /** The target widget's Plasma::Types::FormFactor (0, Planar, until its
     *  settings arrived): the label field is off on a vertical panel. */
    Q_PROPERTY(int targetWidgetFormFactor READ targetWidgetFormFactor NOTIFY widgetSettingsChanged)
    /** The target widget has answered with its settings. Until then there
     *  is nothing to show or send: the settings window holds defaults, or
     *  the last widget's values (review 2026-12-15, D2-OP). */
    Q_PROPERTY(bool widgetSettingsKnown READ widgetSettingsKnown NOTIFY widgetSettingsChanged)
    /** The applet id of the widget the settings were opened from; empty for
     *  none (the launcher's own settings action, a terminal). */
    Q_PROPERTY(QString targetWidgetId READ targetWidgetId NOTIFY targetWidgetChanged)

public:
    explicit PlasmoidClient(QObject *parent = nullptr);

    /** Pin in-process through addToTaskManagerRequested instead of over
     *  D-Bus. Set by a hosting applet; off for the daemon. */
    void setInProcessPin(bool inProcess);

    /** Pin @p desktopFile (an absolute .desktop path) to the Task Manager. */
    Q_INVOKABLE void addToTaskManager(const QString &desktopFile);
    /** True if pinning is possible: in-process, or a plasmoid is on the
     *  bus. The menu hides the action otherwise. */
    [[nodiscard]] Q_INVOKABLE bool canPinToTaskManager() const;

    /** The settings edit the widget @p plasmoidId (its D-Bus object path).
     *  Empty means no origin widget, so nothing to edit. */
    void setTargetWidget(const QString &plasmoidId);
    /** True when the settings window has a widget to edit: it was opened
     *  from one that is still on the bus. */
    [[nodiscard]] Q_INVOKABLE bool hasTargetWidget() const;
    [[nodiscard]] bool targetWidgetIsPanel() const;
    [[nodiscard]] int targetWidgetFormFactor() const;
    [[nodiscard]] QString targetWidgetId() const;
    [[nodiscard]] bool widgetSettingsKnown() const
    {
        return m_target.known;
    }
    /** The target widget's settings as last fetched: its button (icon,
     *  customButtonImage, useCustomButtonImage, menuLabel), globalShortcut
     *  and variant. */
    [[nodiscard]] Q_INVOKABLE QVariantMap widgetSettings() const;
    /** Fetch the widget settings; widgetSettingsChanged() follows. */
    Q_INVOKABLE void requestWidgetSettings();
    /** The target widget gone - removed, or swapped by Alternatives for the
     *  other variant - and one AppGrid widget left: that one is the target
     *  now; more or none, no widget. Asked without waiting; the settings
     *  window asks as it comes to the front (#200). */
    Q_INVOKABLE void followGoneTarget();
    /** @p shortcut as the plasmoid takes it (portable text): QML would turn
     *  a key sequence into the translated text ("Strg+…"). */
    [[nodiscard]] Q_INVOKABLE static QString shortcutText(const QKeySequence &shortcut);
    /** Apply new widget settings (button, shortcut) on the target widget. */
    Q_INVOKABLE void setWidgetSettings(const QVariantMap &values);

Q_SIGNALS:
    /** Pin @p desktopFile in-process (only with setInProcessPin). */
    void addToTaskManagerRequested(const QString &desktopFile);
    /** The settings were opened from another widget while open; re-read its
     *  settings. */
    void targetWidgetChanged();
    /** A requestWidgetSettings() reply arrived, or the target changed and
     *  the last one's are gone. */
    void widgetSettingsChanged();

private:
    // Whether a plasmoid holds the helper name, as the bus last said - asked
    // without waiting (BusPresence): a blocking isServiceRegistered() ran on
    // every context menu and every settings re-bind (review 2026-12-14
    // second round, R1-DS (D)).
    [[nodiscard]] bool plasmoidPresent() const
    {
        return m_plasmoid.present();
    }
    BusPresence m_plasmoid;

    bool m_inProcessPin = false;

    // The widget the settings edit, as one value: a retarget replaces all of
    // it at once, so no field outlives its widget (review 2026-12-14, R1-DS
    // (D)). Its variant and form factor are read from its settings.
    struct Target {
        QString id; // the applet id; empty for none
        QString path; // its object path; empty for none
        QVariantMap settings; // as last fetched
        quint64 serial = 0; // a reply asked for an older target is dropped
        bool known = false; // settings has this widget's answer
    };
    Target m_target;
};
