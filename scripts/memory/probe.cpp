/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Preloaded into the daemon by measure.sh: runs the commands it finds in the
    file $PROBE_COMMAND, writes to $PROBE_OUT, and times the first frames
    after the launcher shows.

      snap <name>     /proc/self/smaps and malloc_info(), read by report.py
      text <text>     types into the search field
      closesettings   closes the settings window
      grab <file>     a picture of the launcher
*/

#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QGuiApplication>
#include <QImage>
#include <QQuickItem>
#include <QQuickWindow>
#include <QTimer>

#include <atomic>
#include <cstdio>
#include <malloc.h>

namespace
{
QElapsedTimer s_shown;
std::atomic<int> s_frames{99};

QQuickItem *searchBar(QQuickItem *item)
{
    if (item->objectName() == QLatin1String("searchBar")) {
        return item;
    }
    const QList<QQuickItem *> children = item->childItems();
    for (QQuickItem *child : children) {
        if (QQuickItem *found = searchBar(child)) {
            return found;
        }
    }
    return nullptr;
}

QQuickWindow *launcher()
{
    const QWindowList windows = QGuiApplication::allWindows();
    for (QWindow *window : windows) {
        auto *quick = qobject_cast<QQuickWindow *>(window);
        if (quick && searchBar(quick->contentItem())) {
            return quick;
        }
    }
    return nullptr;
}

void timeFrames(QQuickWindow *window)
{
    QObject::connect(window, &QWindow::visibleChanged, window, [](bool visible) {
        if (visible) {
            s_shown.start();
            s_frames = 0;
        }
    });
    QObject::connect(
        window,
        &QQuickWindow::frameSwapped,
        window,
        [] {
            const int frame = ++s_frames;
            if (frame == 1 || frame == 3) {
                fprintf(stderr, "PROBE frame %d after %lld ms\n", frame, static_cast<long long>(s_shown.elapsed()));
            }
        },
        Qt::DirectConnection);
}

void snap(const QString &base)
{
    if (FILE *file = fopen(qPrintable(base + QLatin1String(".malloc")), "w")) {
        malloc_info(0, file);
        fclose(file);
    }
    QFile maps(QStringLiteral("/proc/self/smaps"));
    QFile copy(base + QLatin1String(".smaps"));
    if (maps.open(QIODevice::ReadOnly) && copy.open(QIODevice::WriteOnly)) {
        copy.write(maps.readAll());
    }
}

void run(const QString &command, const QString &argument)
{
    const QDir out(qEnvironmentVariable("PROBE_OUT"));
    QQuickWindow *window = launcher();
    if (command == QLatin1String("snap")) {
        snap(out.filePath(argument));
    } else if (command == QLatin1String("text") && window) {
        searchBar(window->contentItem())->setProperty("text", argument);
    } else if (command == QLatin1String("grab") && window) {
        window->grabWindow().save(out.filePath(argument));
    } else if (command == QLatin1String("closesettings")) {
        const QWindowList windows = QGuiApplication::topLevelWindows();
        for (QWindow *other : windows) {
            if (other != window && other->isVisible()) {
                other->close();
            }
        }
    } else {
        fprintf(stderr, "PROBE cannot %s\n", qPrintable(command));
    }
}

void poll()
{
    static QQuickWindow *timed = nullptr;
    if (!timed && (timed = launcher())) {
        timeFrames(timed);
    }
    QFile file(qEnvironmentVariable("PROBE_COMMAND"));
    if (!file.open(QIODevice::ReadOnly)) {
        return;
    }
    const QString line = QString::fromUtf8(file.readAll()).remove(QLatin1Char('\n'));
    file.close();
    file.remove();
    run(line.section(QLatin1Char(' '), 0, 0), line.section(QLatin1Char(' '), 1));
}

void start()
{
    auto *timer = new QTimer(qApp);
    QObject::connect(timer, &QTimer::timeout, qApp, &poll);
    timer->start(100);
}
}

Q_COREAPP_STARTUP_FUNCTION(start)
