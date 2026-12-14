/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include <QKeySequence>
#include <QObject>
#include <QVariantMap>

class KConfig;

/**
 * @brief What the launcher asks of an AppGrid plasmoid.
 *
 * Pinning to the Task Manager needs a live applet and corona. Hosted by an
 * applet (setInProcessPin) the pin goes back to that applet's QML through
 * addToTaskManagerRequested; the standalone daemon has neither, so it asks a
 * plasmoid (either variant) over dev.xarbit.appgrid.Plasmoid instead. The daemon's
 * settings window also reads and writes the panel button of the plasmoid it
 * was opened from (#191).
 */
class PlasmoidClient : public QObject
{
    Q_OBJECT
    /** The settings were opened from a Panel widget: its popup ignores the
     *  launcher window's columns, rows, screen, vertical position and compact
     *  mode. */
    Q_PROPERTY(bool buttonTargetIsPanel READ buttonTargetIsPanel NOTIFY buttonTargetChanged)
    /** The applet id of the widget the settings were opened from; empty for
     *  none (the launcher's own settings action, a terminal). */
    Q_PROPERTY(QString buttonTargetId READ buttonTargetId NOTIFY buttonTargetChanged)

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

    /** Edit the button of the plasmoid @p plasmoidId (its D-Bus object
     *  path). Empty means no origin plasmoid, so nothing to edit. */
    void setButtonTargetId(const QString &plasmoidId);
    /** True when the settings window has a button to edit: it was opened from
     *  a plasmoid that is still on the bus. */
    [[nodiscard]] Q_INVOKABLE bool canConfigureButton() const;
    [[nodiscard]] bool buttonTargetIsPanel() const;
    [[nodiscard]] QString buttonTargetId() const;
    /** The plugin id of applet @p appletId in the shell layout @p appletsrc;
     *  empty when no containment holds it. */
    [[nodiscard]] static QString appletPlugin(const KConfig &appletsrc, const QString &appletId);
    /** The button appearance as last fetched (icon, customButtonImage,
     *  useCustomButtonImage, menuLabel). */
    [[nodiscard]] Q_INVOKABLE QVariantMap buttonAppearance() const;
    /** Fetch the button appearance; buttonAppearanceChanged() follows. */
    Q_INVOKABLE void requestButtonAppearance();
    /** @p shortcut as the plasmoid takes it (portable text): QML would turn
     *  a key sequence into the translated text ("Strg+…"). */
    [[nodiscard]] Q_INVOKABLE static QString shortcutText(const QKeySequence &shortcut);
    /** Apply a new button appearance on the plasmoid. */
    Q_INVOKABLE void setButtonAppearance(const QVariantMap &values);

Q_SIGNALS:
    /** Pin @p desktopFile in-process (only with setInProcessPin). */
    void addToTaskManagerRequested(const QString &desktopFile);
    /** The settings were opened from another plasmoid while open; re-read its
     *  button. */
    void buttonTargetChanged();
    /** A requestButtonAppearance() reply arrived. */
    void buttonAppearanceChanged();

private:
    [[nodiscard]] static bool plasmoidPresent();

    bool m_inProcessPin = false;
    // Object path of the plasmoid whose button the settings edit; empty for none.
    QString m_buttonTargetPath;
    QVariantMap m_buttonAppearance;
    bool m_buttonTargetIsPanel = false;
    QString m_buttonTargetId;
};
