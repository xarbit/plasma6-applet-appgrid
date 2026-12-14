/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "plasmoidclient.h"

#include "appgridconstants.h"
#include "appgridfiles.h"
#include "plasmoidinterface.h"

#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QRegularExpression>

PlasmoidClient::PlasmoidClient(QObject *parent)
    : QObject(parent)
{
}

void PlasmoidClient::setInProcessPin(bool inProcess)
{
    m_inProcessPin = inProcess;
}

bool PlasmoidClient::plasmoidPresent()
{
    auto bus = QDBusConnection::sessionBus();
    return bus.interface() && bus.interface()->isServiceRegistered(AppGrid::PlasmoidDbus::Service);
}

void PlasmoidClient::addToTaskManager(const QString &desktopFile)
{
    if (desktopFile.isEmpty()) {
        return;
    }
    // Pinning (with activities) is what Kicker does in-process via the corona +
    // libtaskmanager. A live applet hosts us: hand it back to QML to run the real
    // ContainmentInterface. The standalone daemon has no corona, so it delegates
    // to the center plasmoid's D-Bus helper instead.
    if (m_inProcessPin) {
        Q_EMIT addToTaskManagerRequested(desktopFile);
        return;
    }
    PlasmoidInterface plasmoid(AppGrid::PlasmoidDbus::Service, AppGrid::PlasmoidDbus::Path, QDBusConnection::sessionBus());
    plasmoid.requestAddToTaskManager(desktopFile);
}

bool PlasmoidClient::canPinToTaskManager() const
{
    return m_inProcessPin || plasmoidPresent();
}

void PlasmoidClient::setTargetWidget(const QString &plasmoidId)
{
    // A launcher started from a terminal / autostart / its own settings action
    // has no origin widget, so it edits none. An applet id is a number;
    // anything else (it comes over the bus and the command line) would make
    // an invalid object path (review 2026-12-13, D14-DS).
    static const QRegularExpression appletId(QStringLiteral("^[0-9]+$"));
    const QString path = appletId.match(plasmoidId).hasMatch() ? AppGrid::PlasmoidDbus::pathFor(plasmoidId) : QString();
    if (m_targetPath == path) {
        return;
    }
    m_targetPath = path;
    // A reply still on its way answers the last target, not this one.
    ++m_requestSerial;
    m_targetId = path.isEmpty() ? QString() : plasmoidId;
    // The last target's appearance and variant are not this one's; the next
    // request fills them in.
    m_widgetSettings.clear();
    m_targetIsPanel = false;
    Q_EMIT targetWidgetChanged();
    Q_EMIT widgetSettingsChanged();
}

bool PlasmoidClient::hasTargetWidget() const
{
    return !m_targetPath.isEmpty() && plasmoidPresent();
}

bool PlasmoidClient::targetWidgetIsPanel() const
{
    return m_targetIsPanel;
}

int PlasmoidClient::targetWidgetFormFactor() const
{
    return m_widgetSettings.value(AppGridFiles::formFactorKey(), 0).toInt();
}

QString PlasmoidClient::targetWidgetId() const
{
    return m_targetId;
}

QVariantMap PlasmoidClient::widgetSettings() const
{
    return m_widgetSettings;
}

void PlasmoidClient::requestWidgetSettings()
{
    if (m_targetPath.isEmpty()) {
        return;
    }
    // Asynchronous: a blocking call here would spin a nested event loop inside
    // the settings window's QML construction (deadlock-prone, can crash). Fetch
    // and notify when the reply lands instead.
    PlasmoidInterface plasmoid(AppGrid::PlasmoidDbus::Service, m_targetPath, QDBusConnection::sessionBus());
    auto *watcher = new QDBusPendingCallWatcher(plasmoid.buttonAppearance(), this);
    const quint64 serial = m_requestSerial;
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, serial](QDBusPendingCallWatcher *call) {
        call->deleteLater();
        // Retargeted since it was asked: this is another widget's answer, and
        // it must neither fill the current one's settings nor, when it says
        // the old widget is gone, clear the current target (review
        // 2026-12-14, D3-DS).
        if (serial != m_requestSerial) {
            return;
        }
        const QDBusPendingReply<QVariantMap> reply = *call;
        if (reply.isValid()) {
            m_widgetSettings = reply.value();
            // The widget says which variant it is (an older one says nothing:
            // center, everything shown).
            m_targetIsPanel = m_widgetSettings.value(AppGridFiles::variantKey()).toString() == QLatin1String("panel");
            Q_EMIT widgetSettingsChanged();
        } else if (reply.error().type() == QDBusError::UnknownObject) {
            // The target widget is gone (removed from its panel) while another
            // one keeps the service name: no widget to edit (review
            // 2026-12-13, D4-MI).
            setTargetWidget(QString());
        }
    });
}

QString PlasmoidClient::shortcutText(const QKeySequence &shortcut)
{
    return shortcut.toString(QKeySequence::PortableText);
}

void PlasmoidClient::setWidgetSettings(const QVariantMap &values)
{
    // No target, no call: an empty object path is not one (D15-DS).
    if (m_targetPath.isEmpty()) {
        return;
    }
    PlasmoidInterface plasmoid(AppGrid::PlasmoidDbus::Service, m_targetPath, QDBusConnection::sessionBus());
    plasmoid.setButtonAppearance(values);
}
