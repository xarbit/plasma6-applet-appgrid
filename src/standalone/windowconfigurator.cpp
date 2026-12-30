/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "standalone/windowconfigurator.h"

#include "common/dbusnames.h"
#include "plasmoidinterface.h"
#include "system/plasmoidclient.h"

#include <LayerShellQt/window.h>
#include <QCursor>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusReply>
#include <QGuiApplication>
#include <QMargins>
#include <QScreen>
#include <QWindow>
#include <outputorderwatcher.h>

namespace
{
// The translucent overlay and the theme background need an alpha channel.
constexpr int kAlphaBufferBits = 8;
// verticalOffsetPercent is a -100..100 share of the centering slack,
// negative towards the top.
constexpr double kPercentScale = 100.0;

void enableAlphaChannel(QWindow *window)
{
    auto fmt = window->format();
    fmt.setAlphaBufferSize(kAlphaBufferBits);
    window->setFormat(fmt);
}

QScreen *screenForCursor()
{
    const QPoint pos = QCursor::pos();
    for (auto *screen : QGuiApplication::screens()) {
        if (screen->geometry().contains(pos)) {
            return screen;
        }
    }
    return nullptr;
}

QScreen *screenByName(const QString &name)
{
    if (name.isEmpty()) {
        return nullptr;
    }
    const auto screens = QGuiApplication::screens();
    for (QScreen *screen : screens) {
        if (screen->name() == name) {
            return screen;
        }
    }
    return nullptr;
}

QScreen *activeScreen()
{
    // KWin is authoritative for the active output. QCursor::pos() is unreliable
    // on Wayland (no global pointer for a non-grabbing client), so match the
    // QScreen by the name KWin reports — exactly how KRunner finds its screen.
    auto msg =
        QDBusMessage::createMethodCall(AppGrid::KWinDbus::Service, AppGrid::KWinDbus::Path, AppGrid::KWinDbus::Interface, AppGrid::KWinDbus::ActiveOutputName);
    // Short timeout on the launcher-open path; fall back to the cursor's screen.
    const QDBusReply<QString> reply = QDBusConnection::sessionBus().call(msg, QDBus::Block, AppGrid::Dbus::OpenPathTimeoutMs);
    QScreen *screen = reply.isValid() ? screenByName(reply.value()) : nullptr;
    return screen ? screen : screenForCursor();
}

QScreen *askPanelScreen(const QString &path)
{
    PlasmoidInterface plasmoid(AppGrid::PlasmoidDbus::Service, path, QDBusConnection::sessionBus());
    plasmoid.setTimeout(AppGrid::Dbus::OpenPathTimeoutMs);
    QDBusPendingReply<QString> reply = plasmoid.panelScreenName();
    reply.waitForFinished();
    return reply.isValid() ? screenByName(reply.value()) : nullptr;
}

QScreen *panelScreen(const QString &originPlasmoidId)
{
    // The daemon has no containment, so ask a plasmoid's helper which screen
    // its panel icon is on (the "open on the panel's screen" option): the one
    // that opened the launcher, at its own path; else, or if it does not
    // answer, whichever holds the shared path.
    if (!originPlasmoidId.isEmpty()) {
        if (QScreen *screen = askPanelScreen(AppGrid::PlasmoidDbus::pathFor(originPlasmoidId))) {
            return screen;
        }
    }
    return askPanelScreen(AppGrid::PlasmoidDbus::Path);
}
}

QString WindowConfigurator::originPlasmoidId() const
{
    return m_owner ? m_owner->targetWidgetId() : QString();
}

WindowConfigurator::WindowConfigurator(const QString &layerScope, QObject *parent)
    : QObject(parent)
    , m_layerScope(layerScope)
    // Made now, not on open: it learns the order asynchronously.
    , m_outputOrder(new OutputOrderWatcher(this))
{
}

QScreen *WindowConfigurator::primaryScreen() const
{
    const QStringList order = m_outputOrder->outputOrder();
    QScreen *screen = order.isEmpty() ? nullptr : screenByName(order.first());
    return screen ? screen : QGuiApplication::primaryScreen();
}

void WindowConfigurator::configurePanelWayland(QWindow *window)
{
    auto *layer = LayerShellQt::Window::get(window);
    layer->setLayer(LayerShellQt::Window::LayerTop);
    layer->setKeyboardInteractivity(LayerShellQt::Window::KeyboardInteractivityOnDemand);
    // m_layerScope decides KWin's WindowType (see the constructor).
    layer->setScope(m_layerScope);
    layer->setExclusiveZone(0);
    // Anchor the top edge only: horizontally the surface stays centered (no
    // left/right anchor), vertically it sits at the top margin set by
    // positionPanelWindow() — that's how the user vertical offset applies to a
    // compositor-placed surface (like KRunner).
    layer->setAnchors(LayerShellQt::Window::AnchorTop);
}

void WindowConfigurator::configurePanelWindow(QWindow *window)
{
    if (!window) {
        return;
    }
    enableAlphaChannel(window);
    configurePanelWayland(window);
}

void WindowConfigurator::configureFocusHolder(QWindow *window)
{
    if (!window) {
        return;
    }
    enableAlphaChannel(window);
    // Clicks go through: an empty input region on Wayland.
    window->setFlag(Qt::WindowTransparentForInput);
    window->resize(1, 1);
    auto *layer = LayerShellQt::Window::get(window);
    layer->setLayer(LayerShellQt::Window::LayerTop);
    layer->setKeyboardInteractivity(LayerShellQt::Window::KeyboardInteractivityOnDemand);
    layer->setActivateOnShow(true);
    layer->setScope(m_layerScope);
    layer->setExclusiveZone(0);
    layer->setAnchors(LayerShellQt::Window::AnchorTop);
}

void WindowConfigurator::positionPanelWindow(QWindow *window, int panelFullHeight, int verticalOffsetPercent, int screenChoice)
{
    if (!window) {
        return;
    }

    // The active output (KWin's), the panel icon's screen (from the plasmoid
    // helper) or the primary one; primary too where the first two are unknown.
    QScreen *target = nullptr;
    if (screenChoice == ActiveScreen) {
        target = activeScreen();
    } else if (screenChoice == PanelScreen) {
        target = panelScreen(originPlasmoidId());
    }
    if (!target) {
        target = primaryScreen();
    }
    if (!target) {
        return;
    }

    // Set the surface's screen EXPLICITLY (not wantsToBeOnActiveScreen): the
    // margin below is computed from this screen's height, so screen + margin must
    // agree. Letting the compositor pick the screen while QML computed the margin
    // off a lagging QScreen is what made the panel jump on a monitor switch.
    window->setScreen(target);
    auto *layer = LayerShellQt::Window::get(window);
    layer->setAnchors(LayerShellQt::Window::AnchorTop);
    // Pin the surface to the chosen output explicitly.
    layer->setScreen(target);

    // Center the full panel; the user vertical offset is a fraction of the slack
    // between the full panel and the screen edge. A compact panel uses the full
    // height too, so it hangs from the full panel's top.
    layer->setMargins(QMargins(0, topMargin(target->geometry().height(), panelFullHeight, verticalOffsetPercent), 0, 0));
}

int WindowConfigurator::topMargin(int screenHeight, int panelFullHeight, int verticalOffsetPercent)
{
    const int centered = (screenHeight - panelFullHeight) / 2;
    const int slack = qMax(0, centered);
    const int offset = qRound(verticalOffsetPercent / kPercentScale * slack);
    return qMax(0, centered + offset);
}
