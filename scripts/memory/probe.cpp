/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Preloaded into the daemon by measure.sh: runs the commands it finds in the
    file $PROBE_COMMAND, writes to $PROBE_OUT, and times the first frames
    after the launcher shows.

      snap <name>     /proc/self/smaps and malloc_info(), read by report.py
      text <text>     types into the search field
      type <text>     types it a key each 60 ms and deletes it again; says
                      how long the event loop stood still after each key
      closesettings   closes the settings window
      grab <file>     a picture of the launcher
      drop <view>     what the view's delegates hold: in use before and after
                      it lets go of them (appGrid, searchResultsList, ...)
      census          how many objects each visible delegate of the views
                      has, and of which classes
      live <file>     every live block with its callers (alloctrack.so
                      preloaded): two of them, before and after, compared by
                      live.py
      walk <file>     the malloc heaps chunk by chunk, after a trim: which
                      pages are in memory, what is in use on them, the class
                      of a chunk that starts with a vtable, the first bytes
                      of a small one, and its callers where alloctrack.so is
                      preloaded too; read by heapwalk.py
*/

#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QGuiApplication>
#include <QHash>
#include <QImage>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QTimer>

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <dlfcn.h>
#include <functional>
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

QQuickItem *findNamed(QQuickItem *item, const char *name)
{
    if (item->objectName() == QLatin1String(name)) {
        return item;
    }
    const QList<QQuickItem *> children = item->childItems();
    for (QQuickItem *child : children) {
        if (QQuickItem *found = findNamed(child, name)) {
            return found;
        }
    }
    return nullptr;
}

void type(QQuickWindow *window, const QString &text)
{
    struct Typing {
        QStringList steps;
        int at = 0;
        QElapsedTimer last;
        double stall = 0;
    };
    auto *typing = new Typing;
    for (int i = 1; i <= text.size(); ++i) {
        typing->steps << text.left(i);
    }
    for (int i = text.size() - 1; i >= 0; --i) {
        typing->steps << text.left(i);
    }
    const int written = int(text.size());
    auto *key = new QTimer(window);
    auto *beat = new QTimer(window);
    typing->last.start();
    QObject::connect(beat, &QTimer::timeout, window, [typing] {
        typing->stall = std::max(typing->stall, typing->last.nsecsElapsed() / 1e6);
        typing->last.start();
    });
    QObject::connect(key, &QTimer::timeout, window, [=] {
        if (typing->at > 0) {
            fprintf(stderr,
                    "PROBE key %s '%s' stall %.1f\n",
                    typing->at <= written ? "write" : "delete",
                    qPrintable(typing->steps.at(typing->at - 1)),
                    typing->stall);
        }
        if (typing->at == typing->steps.size()) {
            key->deleteLater();
            beat->deleteLater();
            delete typing;
            return;
        }
        typing->stall = 0;
        typing->last.start();
        searchBar(window->contentItem())->setProperty("text", typing->steps.at(typing->at++));
    });
    beat->start(1);
    key->start(60);
}

void census(QQuickWindow *window)
{
    std::function<void(QObject *, QHash<QByteArray, int> &, int &)> count = [&](QObject *object, QHash<QByteArray, int> &byClass, int &objects) {
        ++objects;
        byClass[object->metaObject()->className()]++;
        const QObjectList children = object->children();
        for (QObject *child : children) {
            count(child, byClass, objects);
        }
        if (auto *item = qobject_cast<QQuickItem *>(object)) {
            const QList<QQuickItem *> visual = item->childItems();
            for (QQuickItem *child : visual) {
                if (child->parent() != object) {
                    count(child, byClass, objects);
                }
            }
        }
    };
    for (const char *name : {"appGrid", "searchResultsList", "categoryGridView", "menuFolderView"}) {
        auto *view = findNamed(window->contentItem(), name);
        QQuickItem *content = view ? view->property("contentItem").value<QQuickItem *>() : nullptr;
        if (!content || !view->isVisible()) {
            continue;
        }
        int delegates = 0;
        int objects = 0;
        QHash<QByteArray, int> byClass;
        const QList<QQuickItem *> items = content->childItems();
        for (QQuickItem *delegate : items) {
            count(delegate, byClass, objects);
            ++delegates;
        }
        fprintf(stderr, "PROBE census %s: %d delegates, %d objects, %.0f each\n", name, delegates, objects, delegates ? double(objects) / delegates : 0.0);
        QList<QPair<int, QByteArray>> top;
        for (auto it = byClass.cbegin(); it != byClass.cend(); ++it) {
            top.append({it.value(), it.key()});
        }
        std::sort(top.begin(), top.end(), std::greater<>());
        for (qsizetype i = 0; i < std::min<qsizetype>(15, top.size()); ++i) {
            fprintf(stderr, "PROBE census   %5d %s\n", top.at(i).first, top.at(i).second.constData());
        }
    }
}

// What a view's delegates hold: in use before and after it lets go of them
// (its model taken away, the deleted collected).
void drop(QQuickWindow *window, const QString &name)
{
    QQuickItem *view = findNamed(window->contentItem(), name.toUtf8().constData());
    QQuickItem *content = view ? view->property("contentItem").value<QQuickItem *>() : nullptr;
    if (!content) {
        fprintf(stderr, "PROBE drop: no view %s\n", qPrintable(name));
        return;
    }
    const auto settle = [view] {
        QCoreApplication::processEvents();
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        if (QQmlEngine *engine = qmlEngine(view)) {
            engine->collectGarbage();
        }
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        malloc_trim(0);
    };
    const int built = int(content->childItems().size());
    settle();
    const size_t before = mallinfo2().uordblks;
    view->setProperty("model", QVariant());
    settle();
    const double freed = (double(before) - double(mallinfo2().uordblks)) / 1024;
    fprintf(stderr, "PROBE drop %s: %d items, %.0f KB in use freed, %.1f KB each\n", qPrintable(name), built, freed, built ? freed / built : 0.0);
}

// glibc's malloc on x86-64: a chunk's size is in the word before its memory,
// the low bits flags; a chunk is in use when the next one says so. A thread
// heap starts 64 MB aligned with its heap_info, the arena's state after it.
void walk(const QString &file)
{
    malloc_trim(0);
    struct Region {
        quint64 begin;
        quint64 end;
        quint64 first;
        QByteArray name;
    };
    QList<Region> regions;
    QFile maps(QStringLiteral("/proc/self/maps"));
    if (!maps.open(QIODevice::ReadOnly)) {
        return;
    }
    const QByteArray mapsText = maps.readAll();
    for (const QByteArray &line : mapsText.split('\n')) {
        const QList<QByteArray> f = line.simplified().split(' ');
        if (f.size() < 5 || !f.at(1).startsWith("rw")) {
            continue;
        }
        const QList<QByteArray> range = f.at(0).split('-');
        const quint64 begin = range.at(0).toULongLong(nullptr, 16);
        const quint64 end = range.at(1).toULongLong(nullptr, 16);
        if (f.size() > 5 && f.at(5) == "[heap]") {
            regions.append({begin, end, begin + ((16 - (begin + 16) % 16) % 16), "main"});
        } else if (f.size() == 5) {
            constexpr quint64 heapSize = 64ULL << 20;
            for (quint64 h = (begin + heapSize - 1) & ~(heapSize - 1); h + 64 < end; h += heapSize) {
                const quint64 arena = *reinterpret_cast<const quint64 *>(h);
                const quint64 used = *reinterpret_cast<const quint64 *>(h + 16);
                if (arena != h + 48 || used == 0 || h + used > end) {
                    continue;
                }
                // The first chunk: where a chain of 64 sound chunks starts.
                quint64 first = 0;
                for (quint64 c = (arena + 2048) & ~quint64(15); c < arena + 4096 && !first; c += 16) {
                    quint64 q = c;
                    int hops = 0;
                    for (; hops < 64; ++hops) {
                        const quint64 size = *reinterpret_cast<const quint64 *>(q + 8) & ~quint64(7);
                        if (size < 32 || size % 16 || q + size > h + used) {
                            break;
                        }
                        q += size;
                    }
                    if (hops == 64) {
                        first = c;
                    }
                }
                if (first) {
                    regions.append({h, h + used, first, "thread"});
                }
            }
        }
    }
    QFile pagemap(QStringLiteral("/proc/self/pagemap"));
    QFile out(file);
    QFile mapsCopy(file + QStringLiteral(".maps"));
    if (!pagemap.open(QIODevice::ReadOnly) || !out.open(QIODevice::WriteOnly) || !mapsCopy.open(QIODevice::WriteOnly)) {
        return;
    }
    mapsCopy.write(mapsText);
    using Frames = int (*)(void *, quintptr *);
    const auto frames = reinterpret_cast<Frames>(dlsym(RTLD_DEFAULT, "alloctrack_frames"));
    QHash<quint64, QByteArray> vtables;
    for (const Region &region : std::as_const(regions)) {
        pagemap.seek(qint64(region.begin / 4096 * 8));
        const QByteArray entries = pagemap.read(qint64((region.end - region.begin) / 4096 * 8));
        QByteArray resident;
        for (qsizetype i = 0; i + 8 <= entries.size(); i += 8) {
            quint64 entry;
            memcpy(&entry, entries.constData() + i, 8);
            resident += (entry >> 63) & 1 ? '1' : '0';
        }
        out.write("R " + QByteArray::number(region.begin, 16) + ' ' + resident + ' ' + region.name + '\n');
        for (quint64 p = region.first; p + 16 < region.end;) {
            const quint64 size = *reinterpret_cast<const quint64 *>(p + 8) & ~quint64(7);
            if (size < 32 || p + size > region.end) {
                break;
            }
            const quint64 next = p + size;
            const bool used = next + 16 <= region.end && (*reinterpret_cast<const quint64 *>(next + 8) & 1);
            QByteArray what = "-";
            QByteArray callers;
            if (used) {
                const quint64 word = *reinterpret_cast<const quint64 *>(p + 16);
                auto it = vtables.constFind(word);
                if (it == vtables.cend()) {
                    Dl_info info{};
                    const bool vtable =
                        word > 4096 && dladdr(reinterpret_cast<void *>(word), &info) && info.dli_sname && strncmp(info.dli_sname, "_ZTV", 4) == 0;
                    it = vtables.insert(word, vtable ? QByteArray(info.dli_sname) : QByteArray());
                }
                if (!it.value().isEmpty()) {
                    what = it.value();
                } else if (size <= 272) {
                    what = '~' + QByteArray(reinterpret_cast<const char *>(p + 16), int(std::min<quint64>(size - 16, 64))).toHex();
                }
                quintptr callerFrames[8];
                if (frames && frames(reinterpret_cast<void *>(p + 16), callerFrames)) {
                    callers = " @";
                    for (quintptr frame : callerFrames) {
                        if (!frame) {
                            break;
                        }
                        callers += QByteArray::number(frame, 16) + ',';
                    }
                }
            }
            out.write((used ? "U " : "F ") + QByteArray::number(p, 16) + ' ' + QByteArray::number(size) + ' ' + what + callers + '\n');
            if (next + 16 > region.end) {
                break;
            }
            p = next;
        }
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
    } else if (command == QLatin1String("type") && window) {
        type(window, argument);
    } else if (command == QLatin1String("census") && window) {
        census(window);
    } else if (command == QLatin1String("drop") && window) {
        drop(window, argument);
    } else if (command == QLatin1String("live")) {
        // Every live block with its callers, where alloctrack.so is preloaded:
        // two of these, before and after, say what something holds (live.py).
        using Dump = int (*)(int);
        if (const auto dump = reinterpret_cast<Dump>(dlsym(RTLD_DEFAULT, "alloctrack_dump"))) {
            QFile file(out.filePath(argument));
            if (file.open(QIODevice::WriteOnly)) {
                QFile maps(QStringLiteral("/proc/self/maps"));
                QFile mapsCopy(file.fileName() + QStringLiteral(".maps"));
                if (maps.open(QIODevice::ReadOnly) && mapsCopy.open(QIODevice::WriteOnly)) {
                    mapsCopy.write(maps.readAll());
                }
                fprintf(stderr, "PROBE live %s: %d blocks\n", qPrintable(argument), dump(file.handle()));
            }
        }
    } else if (command == QLatin1String("walk")) {
        walk(out.filePath(argument));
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

// The grid's place and its header's height, each frame the GUI thread
// prepares, for the first ones after the window shows: a header (the recents
// row) that grows after the first frame moves the grid (STAYTOP=1).
void traceGrid(QQuickWindow *window)
{
    static int prepared = 99;
    QObject::connect(window, &QWindow::visibleChanged, window, [](bool visible) {
        if (visible) {
            prepared = 0;
        }
    });
    QObject::connect(window, &QQuickWindow::afterAnimating, window, [window] {
        if (prepared >= 15) {
            return;
        }
        ++prepared;
        QQuickItem *grid = findNamed(window->contentItem(), "appGrid");
        if (!grid) {
            fprintf(stderr, "PROBE grid %d: none\n", prepared);
            return;
        }
        auto *header = grid->property("headerItem").value<QQuickItem *>();
        fprintf(stderr,
                "PROBE grid %d at %lld ms: contentY %.1f originY %.1f header %.1f visible %d count %d\n",
                prepared,
                static_cast<long long>(s_shown.elapsed()),
                grid->property("contentY").toReal(),
                grid->property("originY").toReal(),
                header ? header->height() : -1.0,
                grid->isVisible() ? 1 : 0,
                grid->property("count").toInt());
    });
}

// Every change of the grid and its header from the daemon's start until the
// first open is drawn (STAYTOP=1), sampled each pass of the event loop: what
// put it where the first frame finds it.
void watchGrid(QQuickWindow *window)
{
    static bool watching = false;
    if (watching) {
        return;
    }
    QQuickItem *grid = findNamed(window->contentItem(), "appGrid");
    if (!grid) {
        return;
    }
    watching = true;
    auto *since = new QElapsedTimer;
    since->start();
    auto *last = new QString;
    auto *sample = new QTimer(grid);
    sample->setInterval(0);
    QObject::connect(sample, &QTimer::timeout, grid, [=] {
        if (s_frames != 99 && s_frames > 3) {
            sample->stop();
            return;
        }
        auto *header = grid->property("headerItem").value<QQuickItem *>();
        const QString now = QString::asprintf("contentY %.1f originY %.1f header %.1f gridVisible %d windowVisible %d height %.1f count %d",
                                              grid->property("contentY").toReal(),
                                              grid->property("originY").toReal(),
                                              header ? header->height() : -1.0,
                                              grid->isVisible() ? 1 : 0,
                                              window->isVisible() ? 1 : 0,
                                              grid->height(),
                                              grid->property("count").toInt());
        if (now != *last) {
            *last = now;
            fprintf(stderr, "PROBE move at %lld ms: %s\n", static_cast<long long>(since->elapsed()), qPrintable(now));
        }
    });
    sample->start();
}

void poll()
{
    static QQuickWindow *timed = nullptr;
    if (!timed && (timed = launcher())) {
        timeFrames(timed);
        if (qEnvironmentVariableIsSet("STAYTOP")) {
            traceGrid(timed);
        }
    }
    if (timed && qEnvironmentVariableIsSet("STAYTOP")) {
        watchGrid(timed);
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
    // Not the settings' own process the daemon starts (appgrid --configure):
    // it would take the daemon's commands.
    if (QCoreApplication::arguments().contains(QStringLiteral("--configure"))) {
        return;
    }
    auto *timer = new QTimer(qApp);
    QObject::connect(timer, &QTimer::timeout, qApp, &poll);
    timer->start(100);
}
}

Q_COREAPP_STARTUP_FUNCTION(start)
