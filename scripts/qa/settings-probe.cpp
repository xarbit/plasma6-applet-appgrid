// SPDX-FileCopyrightText: 2026 AppGrid Contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// Preloaded into `appgrid --configure` by settings-window.sh: it opens every
// page of the settings window, then every page again at three window sizes,
// so what Qt warns about (binding loops, a style's complaints) is in the log
// with the step that caused it ("CFGPROBE ...").
#include <QCoreApplication>
#include <QGuiApplication>
#include <QQuickItem>
#include <QQuickWindow>
#include <QTimer>
#include <cstdio>

static QQuickItem *findNamed(QQuickItem *item, const char *name)
{
    if (item->objectName() == QLatin1String(name))
        return item;
    for (QQuickItem *child : item->childItems())
        if (QQuickItem *f = findNamed(child, name))
            return f;
    return nullptr;
}

static QQuickWindow *settingsWindow()
{
    for (QWindow *w : QGuiApplication::topLevelWindows())
        if (auto *q = qobject_cast<QQuickWindow *>(w); q && q->isVisible())
            return q;
    return nullptr;
}

static void step(int n)
{
    QQuickWindow *win = settingsWindow();
    if (!win) {
        if (n < 100)
            QTimer::singleShot(200, [n] { step(n + 1); });
        return;
    }
    QQuickItem *sidebar = findNamed(win->contentItem(), "sidebar");
    const int count = sidebar ? sidebar->property("count").toInt() : 0;
    static int stage = 0;
    static int page = 0;
    static const QSize sizes[] = {{1300, 900}, {700, 500}, {1600, 1000}, {970, 680}};
    if (stage == 0) {
        if (page < count) {
            fprintf(stderr, "CFGPROBE page %d\n", page);
            sidebar->setProperty("currentIndex", page++);
        } else {
            stage = 1;
            page = 0;
        }
    } else if (stage <= 4) {
        const QSize s = sizes[stage - 1];
        fprintf(stderr, "CFGPROBE resize %dx%d\n", s.width(), s.height());
        win->resize(s);
        if (page < count) {
            sidebar->setProperty("currentIndex", page++);
            fprintf(stderr, "CFGPROBE page %d at that size\n", page - 1);
            QTimer::singleShot(400, [] { step(0); });
            return;
        }
        page = 0;
        ++stage;
    } else {
        fprintf(stderr, "CFGPROBE done\n");
        QGuiApplication::quit();
        return;
    }
    QTimer::singleShot(700, [] { step(0); });
}

static void start()
{
    QTimer::singleShot(4000, [] { step(0); });
}
Q_COREAPP_STARTUP_FUNCTION(start)
