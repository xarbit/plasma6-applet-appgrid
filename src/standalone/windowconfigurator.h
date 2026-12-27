/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include <QObject>
#include <QString>

class OutputOrderWatcher;
class PlasmoidClient;
class QScreen;
class QWindow;

/**
 * @brief Owns the standalone daemon's launcher-window surface configuration.
 *
 * Layer-shell setup (Wayland; Plasma 6.8 has no X11 session) and the atomic
 * screen-pick-plus-vertical-center positioning the panel needs on a
 * multi-monitor setup: side effects on a QWindow and a little KWin/plasmoid
 * D-Bus to find the right output. The daemon owns one and hands it to its QML;
 * the screen-picking helpers are free functions in the .cpp.
 */
class WindowConfigurator : public QObject
{
    Q_OBJECT

public:
    /** The screen the launcher opens on (the openOnScreen setting, #236). */
    enum ScreenChoice {
        ActiveScreen = 0, ///< the output under attention (KWin's active output)
        PanelScreen = 1, ///< the screen of the panel icon that opened it
        PrimaryScreen = 2, ///< the primary screen set in the display settings
    };
    Q_ENUM(ScreenChoice)

    /** @p layerScope decides KWin's WindowType for the window: the daemon uses a
     *  scope KWin maps to WindowType::Normal, so every window open/close effect
     *  animates it like KRunner. */
    explicit WindowConfigurator(const QString &layerScope, QObject *parent = nullptr);

    /** Configure @p window as the centered, content-sized panel surface that
     *  carries the theme background and blur. */
    Q_INVOKABLE void configurePanelWindow(QWindow *window);

    /** Configure @p window as the focus holder after a launch: a 1x1,
     *  fully transparent surface that takes no pointer input but takes the
     *  keyboard focus when shown, so the launcher can vanish at once while
     *  focus stays with AppGrid until the launched app activates (#237). */
    Q_INVOKABLE void configureFocusHolder(QWindow *window);

    /** Place the panel surface on the right screen and center it vertically in one
     *  atomic step (KRunner's model): pick the target screen by @p screenChoice
     *  (a ScreenChoice; primary where the panel's is not known) — set the layer
     *  surface to it explicitly, and set the top margin from THAT screen's height:
     *  (height - @p panelFullHeight)/2 plus @p verticalOffsetPercent of the slack.
     *  Wayland-only. */
    // A Q_INVOKABLE for QML: must stay a non-static member for moc.
    // cppcheck-suppress functionStatic
    Q_INVOKABLE void positionPanelWindow(QWindow *window, int panelFullHeight, int verticalOffsetPercent, int screenChoice);
    /** positionPanelWindow()'s top margin on a screen @p screenHeight high:
     *  the full panel centred, moved @p verticalOffsetPercent (-100..100) of
     *  the slack to the edge, never above the screen's top. */
    [[nodiscard]] static int topMargin(int screenHeight, int panelFullHeight, int verticalOffsetPercent);

    /** Who owns this launcher session: its target widget - the plasmoid
     *  that opened it, empty for none (a shortcut) - is the one "open on the
     *  panel's screen" asks for its screen. One owner, validated once, for
     *  the placement and the settings (review 2026-12-15, D3-SO = D5-OP). */
    void setOwner(const PlasmoidClient *owner)
    {
        m_owner = owner;
    }
    /** The owner's widget id; empty without one. */
    [[nodiscard]] QString originPlasmoidId() const;

private:
    // The only stateful step: the layer scope decides KWin's WindowType.
    void configurePanelWayland(QWindow *window);

    // The primary screen as Plasma sets it: the first output of KWin's order.
    [[nodiscard]] QScreen *primaryScreen() const;

    const QString m_layerScope;
    const PlasmoidClient *m_owner = nullptr;
    // Plasma's output order (Wayland); Qt's primaryScreen() does not follow
    // the one set in the display settings.
    OutputOrderWatcher *const m_outputOrder;
};
