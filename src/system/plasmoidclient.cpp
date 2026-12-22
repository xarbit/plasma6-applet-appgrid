/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "system/plasmoidclient.h"

#include "appgrid_debug.h"
#include "common/appgridfiles.h"
#include "common/dbusnames.h"
#include "plasmoidinterface.h"

#include <QDBusConnection>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QRegularExpression>

#include <functional>

namespace
{
// A call the widget refuses (gone, an older one, plasmashell busy) is
// logged; it was dropped unseen (review 2026-12-15, D4-SO). @p then runs
// once it has answered, either way.
void logRefusal(const QDBusPendingCall &call, const char *method, QObject *context, const std::function<void()> &then = {})
{
    auto *watcher = new QDBusPendingCallWatcher(call, context);
    QObject::connect(watcher, &QDBusPendingCallWatcher::finished, context, [method, then](QDBusPendingCallWatcher *finished) {
        finished->deleteLater();
        if (finished->isError()) {
            qCWarning(APPGRID).noquote() << "the AppGrid widget refused" << method << ":" << finished->error().message();
        }
        if (then) {
            then();
        }
    });
}
}

PlasmoidClient::PlasmoidClient(QObject *parent)
    : QObject(parent)
    , m_plasmoid(AppGrid::PlasmoidDbus::Service)
{
    // hasTargetWidget() follows the helper's presence.
    connect(&m_plasmoid, &BusPresence::ownerChanged, this, [this]() {
        if (!m_target.path.isEmpty()) {
            Q_EMIT targetWidgetChanged();
        }
    });
}

void PlasmoidClient::setInProcessPin(bool inProcess)
{
    m_inProcessPin = inProcess;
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
    logRefusal(plasmoid.requestAddToTaskManager(desktopFile), "requestAddToTaskManager", this);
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
    if (m_target.path == path) {
        return;
    }
    // A new target, nothing of the last one's: its settings come with the
    // next request, and a reply still on its way (the old serial) is dropped.
    m_target = Target{path.isEmpty() ? QString() : plasmoidId, path, {}, m_target.serial + 1};
    Q_EMIT targetWidgetChanged();
    Q_EMIT widgetSettingsChanged();
}

bool PlasmoidClient::hasTargetWidget() const
{
    return !m_target.path.isEmpty() && plasmoidPresent();
}

bool PlasmoidClient::targetWidgetIsPanel() const
{
    // An older widget does not say: center, everything shown.
    return m_target.settings.value(AppGridFiles::variantKey()).toString() == QLatin1String("panel");
}

int PlasmoidClient::targetWidgetFormFactor() const
{
    return m_target.settings.value(AppGridFiles::formFactorKey(), 0).toInt();
}

QString PlasmoidClient::targetWidgetId() const
{
    return m_target.id;
}

QVariantMap PlasmoidClient::widgetSettings() const
{
    return m_target.settings;
}

void PlasmoidClient::requestWidgetSettings()
{
    if (m_target.path.isEmpty()) {
        return;
    }
    // Asynchronous: a blocking call here would spin a nested event loop inside
    // the settings window's QML construction (deadlock-prone, can crash). Fetch
    // and notify when the reply lands instead.
    PlasmoidInterface plasmoid(AppGrid::PlasmoidDbus::Service, m_target.path, QDBusConnection::sessionBus());
    // Not the bus's 25 s: the widget fields stay hidden until the answer.
    plasmoid.setTimeout(AppGrid::Dbus::CallTimeoutMs);
    auto *watcher = new QDBusPendingCallWatcher(plasmoid.buttonAppearance(), this);
    const quint64 serial = m_target.serial;
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, serial](QDBusPendingCallWatcher *call) {
        call->deleteLater();
        // Retargeted since it was asked: this is another widget's answer, and
        // it must neither fill the current one's settings nor, when it says
        // the old widget is gone, clear the current target (review
        // 2026-12-14, D3-DS).
        if (serial != m_target.serial) {
            return;
        }
        const QDBusPendingReply<QVariantMap> reply = *call;
        if (reply.isValid()) {
            m_target.settings = reply.value();
            m_target.known = true;
            Q_EMIT widgetSettingsChanged();
        } else if (reply.error().type() == QDBusError::UnknownObject) {
            // The target widget is gone (removed from its panel) while another
            // one keeps the service name: no widget to edit (review
            // 2026-12-13, D4-MI).
            setTargetWidget(QString());
        }
    });
}

void PlasmoidClient::followGoneTarget()
{
    if (m_target.path.isEmpty()) {
        return;
    }
    // Each widget serves its object under /Plasmoid/<id>: introspected, the
    // ids of all that are there.
    const QDBusMessage introspect = QDBusMessage::createMethodCall(AppGrid::PlasmoidDbus::Service,
                                                                   AppGrid::PlasmoidDbus::Path,
                                                                   QStringLiteral("org.freedesktop.DBus.Introspectable"),
                                                                   QStringLiteral("Introspect"));
    auto *watcher = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(introspect, AppGrid::Dbus::CallTimeoutMs), this);
    const quint64 serial = m_target.serial;
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, serial](QDBusPendingCallWatcher *call) {
        call->deleteLater();
        const QDBusPendingReply<QString> reply = *call;
        if (serial != m_target.serial) {
            return;
        }
        QStringList widgets;
        if (reply.isValid()) {
            static const QRegularExpression node(QStringLiteral("<node name=\"([0-9]+)\""));
            for (auto match = node.globalMatch(reply.value()); match.hasNext();) {
                widgets << match.next().captured(1);
            }
        } else if (reply.error().type() != QDBusError::ServiceUnknown) {
            return; // not known: keep it
        }
        if (!widgets.contains(m_target.id)) {
            setTargetWidget(widgets.size() == 1 ? widgets.constFirst() : QString());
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
    if (m_target.path.isEmpty()) {
        return;
    }
    PlasmoidInterface plasmoid(AppGrid::PlasmoidDbus::Service, m_target.path, QDBusConnection::sessionBus());
    // Then the widget's own settings again: what it did not take (an older
    // widget, a value it drops) is not left standing (review of stage 3,
    // 2026-12-16). A retarget in between asks the new target, as it should.
    logRefusal(plasmoid.setButtonAppearance(values), "setButtonAppearance", this, [this] {
        requestWidgetSettings();
    });
    // What was sent shows at once, not the old values until the widget has
    // answered (review 2026-12-15, D10-SO).
    if (m_target.known) {
        m_target.settings.insert(values);
        Q_EMIT widgetSettingsChanged();
    }
}
