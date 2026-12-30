/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "standalone/settingsprocess.h"

#include "appgrid_debug.h"
#include "appgridconfig.h"
#include "common/dbusnames.h"
#include "core/appgridcontroller.h"
#include "core/qmltypes.h"
#include "standalone/settingswindow.h"
#include "state/sharedsettings.h"
#include "system/plasmoidclient.h"
#include "system/standalonecli.h"

#include <KWindowSystem>

#include <QApplication>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QEventLoop>
#include <QThread>

#include <sys/prctl.h>

namespace
{
// The token KIO started this process with: the window takes the focus with
// it. Taken out of the environment, so nothing this process starts reuses it.
QString takeActivationToken()
{
    const QString token = qEnvironmentVariable("XDG_ACTIVATION_TOKEN");
    qunsetenv("XDG_ACTIVATION_TOKEN");
    return token;
}

void useActivationToken(const QString &token)
{
    if (!token.isEmpty()) {
        KWindowSystem::setCurrentXdgActivationToken(token);
    }
}
}

bool SettingsProcess::claim()
{
    QDBusConnection bus = QDBusConnection::sessionBus();
    if (!bus.registerService(AppGrid::SettingsDbus::Service)) {
        return false;
    }
    bus.registerObject(AppGrid::SettingsDbus::Path, this, QDBusConnection::ExportScriptableSlots);
    return true;
}

SettingsProcess::HandOver SettingsProcess::handOver(const QString &plasmoidId)
{
    QDBusMessage show = QDBusMessage::createMethodCall(AppGrid::SettingsDbus::Service,
                                                       AppGrid::SettingsDbus::Path,
                                                       AppGrid::SettingsDbus::Interface,
                                                       AppGrid::SettingsDbus::MethodShow);
    // Taken only once it is handed over: a try that fails leaves it to the
    // window this process may show after all.
    show << plasmoidId << qEnvironmentVariable("XDG_ACTIVATION_TOKEN");
    // Not D-Bus's 25 s: a hung settings window kept a second launch waiting
    // minutes, the tries below times that.
    const QDBusMessage reply = QDBusConnection::sessionBus().call(show, QDBus::Block, AppGrid::Dbus::CallTimeoutMs);
    if (reply.type() == QDBusMessage::ReplyMessage) {
        (void)takeActivationToken();
        return HandOver::Taken;
    }
    return reply.errorName() == QLatin1String("org.freedesktop.DBus.Error.NoReply") ? HandOver::Hung : HandOver::NoneThere;
}

void SettingsProcess::release()
{
    QDBusConnection bus = QDBusConnection::sessionBus();
    bus.unregisterObject(AppGrid::SettingsDbus::Path);
    bus.unregisterService(AppGrid::SettingsDbus::Service);
}

void SettingsProcess::Show(const QString &plasmoidId, const QString &activationToken)
{
    Q_EMIT showRequested(plasmoidId, activationToken);
}

int SettingsProcess::run(QApplication &app, const QString &plasmoidId)
{
    // Told apart from the daemon in a process list, and by `pkill -x appgrid`.
    prctl(PR_SET_NAME, AppGrid::Standalone::SettingsProcessName);
    SettingsProcess process;
    // One that runs takes this launch over; one that went away meanwhile
    // (closing, its name about to go) leaves it to this one.
    constexpr int kTries = 20;
    constexpr int kRetryMs = 50;
    bool claimed = process.claim();
    for (int i = 0; !claimed && i < kTries; ++i) {
        const HandOver handed = handOver(plasmoidId);
        if (handed == HandOver::Taken) {
            return 0;
        }
        if (handed == HandOver::Hung) {
            qCWarning(APPGRID) << "the settings window that runs does not answer";
            return 1;
        }
        QThread::msleep(kRetryMs);
        claimed = process.claim();
    }
    if (!claimed) {
        // No window, and none that runs answered: said, not a silent end
        // (no session bus, most likely).
        qCWarning(APPGRID) << "the settings window could not start: its D-Bus name could not be taken";
        return 1;
    }
    // Launches that come while this one starts: the last one counts, as
    // the window shows.
    QString wantedWidget = plasmoidId;
    QString token = takeActivationToken();
    SettingsWindow *shown = nullptr;
    AppGridController controller;
    const auto showFor = [&] {
        controller.plasmoidClient()->setTargetWidget(wantedWidget);
        useActivationToken(token);
        token.clear();
        return shown->show();
    };
    QObject::connect(&process, &SettingsProcess::showRequested, &app, [&](const QString &id, const QString &activationToken) {
        wantedWidget = id;
        token = activationToken;
        if (shown) {
            showFor();
        }
    });

    AppGridQml::registerTypes();
    AppGridConfig config;
    controller.setConfig(&config);
    // What the window edits until Apply (see ConfigWindow.qml), and the
    // settings as the daemon or a widget writes them meanwhile.
    AppGridConfig buffer;
    SharedSettings::follow(&config, &app);
    // The app model scans on the first pass of the event loop; the category
    // list the pages show is read as they load (as the daemon does it).
    constexpr int kModelScanBudgetMs = 500;
    QCoreApplication::processEvents(QEventLoop::AllEvents, kModelScanBudgetMs);

    SettingsWindow window(&config, &buffer, &controller, [&app, &process] {
        // No launch handed to a window that is going; what it sent the
        // widget (its button, Apply) is on the bus before it ends: a call
        // there and back goes out after it.
        process.release();
        if (QDBusConnectionInterface *bus = QDBusConnection::sessionBus().interface()) {
            (void)bus->isServiceRegistered(AppGrid::SettingsDbus::Service);
        }
        app.quit();
    });
    shown = &window;
    if (!showFor()) {
        return 1;
    }
    return app.exec();
}
