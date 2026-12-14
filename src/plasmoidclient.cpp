/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "plasmoidclient.h"

#include "appgridconstants.h"
#include "plasmoidinterface.h"

#include <KConfig>
#include <KConfigGroup>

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

void PlasmoidClient::setButtonTargetId(const QString &plasmoidId)
{
    // A launcher started from a terminal / autostart / its own settings action
    // has no origin plasmoid, so it edits no button. An applet id is a number;
    // anything else (it comes over the bus and the command line) would make
    // an invalid object path (review 2026-12-13, D14-DS).
    static const QRegularExpression appletId(QStringLiteral("^[0-9]+$"));
    const QString path = appletId.match(plasmoidId).hasMatch() ? AppGrid::PlasmoidDbus::pathFor(plasmoidId) : QString();
    if (m_buttonTargetPath == path) {
        return;
    }
    m_buttonTargetPath = path;
    m_buttonTargetId = path.isEmpty() ? QString() : plasmoidId;
    // The last target's appearance is not this one's; the next request fills
    // it in.
    m_buttonAppearance.clear();
    // Which variant it is comes from the shell layout, which names every
    // applet's plugin (nothing to ask over the bus first). Read fresh, not the shared cache: a widget added since the
    // daemon started is in the file, not in a cached copy.
    m_buttonTargetIsPanel =
        !path.isEmpty() && appletPlugin(KConfig(AppGrid::ShellLayout::AppletsConfig, KConfig::SimpleConfig), plasmoidId) == AppGrid::ShellLayout::PanelPlugin;
    Q_EMIT buttonTargetChanged();
}

bool PlasmoidClient::canConfigureButton() const
{
    return !m_buttonTargetPath.isEmpty() && plasmoidPresent();
}

bool PlasmoidClient::buttonTargetIsPanel() const
{
    return m_buttonTargetIsPanel;
}

QString PlasmoidClient::buttonTargetId() const
{
    return m_buttonTargetId;
}

QString PlasmoidClient::appletPlugin(const KConfig &appletsrc, const QString &appletId)
{
    // [Containments][<c>][Applets][<id>] plugin=... ; applet ids are unique
    // across containments.
    const KConfigGroup containments = appletsrc.group(AppGrid::ShellLayout::ContainmentsGroup);
    const auto ids = containments.groupList();
    for (const QString &id : ids) {
        const KConfigGroup applets = containments.group(id).group(AppGrid::ShellLayout::AppletsGroup);
        if (applets.hasGroup(appletId)) {
            return applets.group(appletId).readEntry(AppGrid::ShellLayout::PluginKey);
        }
    }
    return {};
}

QVariantMap PlasmoidClient::buttonAppearance() const
{
    return m_buttonAppearance;
}

void PlasmoidClient::requestButtonAppearance()
{
    if (m_buttonTargetPath.isEmpty()) {
        return;
    }
    // Asynchronous: a blocking call here would spin a nested event loop inside
    // the settings window's QML construction (deadlock-prone, can crash). Fetch
    // and notify when the reply lands instead.
    PlasmoidInterface plasmoid(AppGrid::PlasmoidDbus::Service, m_buttonTargetPath, QDBusConnection::sessionBus());
    auto *watcher = new QDBusPendingCallWatcher(plasmoid.buttonAppearance(), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this](QDBusPendingCallWatcher *call) {
        const QDBusPendingReply<QVariantMap> reply = *call;
        if (reply.isValid()) {
            m_buttonAppearance = reply.value();
            Q_EMIT buttonAppearanceChanged();
        } else if (reply.error().type() == QDBusError::UnknownObject) {
            // The target widget is gone (removed from its panel) while another
            // one keeps the service name: no button to edit (review
            // 2026-12-13, D4-MI).
            setButtonTargetId(QString());
        }
        call->deleteLater();
    });
}

QString PlasmoidClient::shortcutText(const QKeySequence &shortcut)
{
    return shortcut.toString(QKeySequence::PortableText);
}

void PlasmoidClient::setButtonAppearance(const QVariantMap &values)
{
    // No target, no call: an empty object path is not one (D15-DS).
    if (m_buttonTargetPath.isEmpty()) {
        return;
    }
    PlasmoidInterface plasmoid(AppGrid::PlasmoidDbus::Service, m_buttonTargetPath, QDBusConnection::sessionBus());
    plasmoid.setButtonAppearance(values);
}
