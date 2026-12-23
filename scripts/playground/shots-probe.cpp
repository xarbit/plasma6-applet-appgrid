// SPDX-FileCopyrightText: 2026 AppGrid Contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// Preloaded by screenshots.sh into the daemon, the settings it starts
// (appgrid --configure) and plasmashell: each runs the commands it finds in
// the file $SHOTS_COMMAND.<daemon|settings|shell>, then removes the file, so
// the script knows it is done.
//
//   text <text>          the search field's text (the launcher's or the popup's)
//   type <text>          the same, a letter each 130 ms, as one types
//   key <sequence>       a key press, as QKeySequence spells it (Ctrl+Tab, Down)
//   page <n>             the settings' page n
//   pages <file>         the settings' pages, one name a line
//   size <w>x<h>         the settings window's size
//   grab <file>          a picture of the window alone, as it is drawn
//   at <name> [index|last]
//                        where the item is in the window - the view's or
//                        the repeater's item at index, or the item itself:
//                        "x y" of its middle, to the file "at"
//   at label <text>      the same for the item showing that text, scrolled
//                        into sight first
//   at space <name>      free space in the view, near its bottom
//   popups               how many dialogs or popups are open in the window,
//                        to the file "popups" (a scene leaves none)
//   menu <text>          in the open menu, the entry's place among those one
//                        can pick (from 1, 0: none), to the file "menu"
//   scroll <n>           the settings page n screens down; writes "1" to
//                        scrolled if it moved, "0" at its end
#include <QApplication>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QKeyEvent>
#include <QKeySequence>
#include <QMenu>
#include <QQuickItem>
#include <QQuickWindow>
#include <QTimer>
#include <algorithm>
#include <cstdio>

namespace
{
QQuickItem *findNamed(QQuickItem *item, const QString &name)
{
    if (!item->isVisible()) {
        return nullptr;
    }
    if (item->objectName() == name) {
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

// The visible window with @p name in it (searchBar: the launcher or the
// popup; sidebar: the settings).
QQuickWindow *windowWith(const QString &name)
{
    const QWindowList windows = QGuiApplication::allWindows();
    for (QWindow *window : windows) {
        auto *quick = qobject_cast<QQuickWindow *>(window);
        if (quick && quick->isVisible() && findNamed(quick->contentItem(), name)) {
            return quick;
        }
    }
    return nullptr;
}

QString role()
{
    const QStringList arguments = QCoreApplication::arguments();
    if (arguments.contains(QStringLiteral("--configure"))) {
        return QStringLiteral("settings");
    }
    return arguments.value(0).endsWith(QStringLiteral("plasmashell")) ? QStringLiteral("shell") : QStringLiteral("daemon");
}

void press(QQuickWindow *window, const QString &spelled)
{
    const QKeySequence sequence(spelled);
    if (sequence.isEmpty()) {
        return;
    }
    const QKeyCombination combination = sequence[0];
    QKeyEvent down(QEvent::KeyPress, combination.key(), combination.keyboardModifiers());
    QKeyEvent up(QEvent::KeyRelease, combination.key(), combination.keyboardModifiers());
    QGuiApplication::sendEvent(window, &down);
    QGuiApplication::sendEvent(window, &up);
}

QQuickItem *firstRepeater(QQuickItem *item)
{
    const QList<QQuickItem *> children = item->childItems();
    for (QQuickItem *child : children) {
        if (child->inherits("QQuickRepeater")) {
            return child;
        }
        if (QQuickItem *found = firstRepeater(child)) {
            return found;
        }
    }
    return nullptr;
}

QString plain(QString text)
{
    return text.remove(QLatin1Char('&'));
}

// The visible item showing @p text - a label, a button's, a check box's.
QQuickItem *findLabel(QQuickItem *item, const QString &text)
{
    if (!item->isVisible() || item->opacity() == 0) {
        return nullptr;
    }
    const QVariant shown = item->property("text");
    if (shown.isValid() && plain(shown.toString()) == text) {
        return item;
    }
    const QList<QQuickItem *> children = item->childItems();
    for (QQuickItem *child : children) {
        if (QQuickItem *found = findLabel(child, text)) {
            return found;
        }
    }
    return nullptr;
}

// In sight: each Flickable it is in scrolled so that it is.
void scrollTo(QQuickItem *item)
{
    for (QQuickItem *parent = item->parentItem(); parent; parent = parent->parentItem()) {
        if (!parent->inherits("QQuickFlickable")) {
            continue;
        }
        QQuickItem *content = qvariant_cast<QQuickItem *>(parent->property("contentItem"));
        if (!content) {
            continue;
        }
        const qreal y = item->mapToItem(content, QPointF(0, 0)).y();
        const qreal height = parent->height();
        const qreal top = parent->property("contentY").toReal();
        if (y < top || y + item->height() > top + height) {
            const qreal end = std::max<qreal>(0, parent->property("contentHeight").toReal() - height);
            parent->setProperty("contentY", std::clamp(y - height / 3, qreal(0), end));
        }
    }
}

void at(QQuickWindow *window, const QStringList &words, const QDir &out)
{
    QQuickItem *item = nullptr;
    if (words.value(0) == QLatin1String("space")) {
        // Below the last row: a place with no tile, as one right-clicks it.
        QQuickItem *view = findNamed(window->contentItem(), words.value(1));
        QFile file(out.filePath(QStringLiteral("at")));
        if (view && file.open(QIODevice::WriteOnly)) {
            const QPointF free = view->mapToScene(QPointF(view->width() * 0.75, view->height() * 0.88));
            file.write(QByteArray::number(qRound(free.x())) + ' ' + QByteArray::number(qRound(free.y())));
        }
        return;
    }
    if (words.value(0) == QLatin1String("label")) {
        item = findLabel(window->contentItem(), words.mid(1).join(QLatin1Char(' ')));
        if (item) {
            scrollTo(item);
        }
    } else {
        item = findNamed(window->contentItem(), words.value(0));
    }
    if (item && words.size() > 1 && words.value(0) != QLatin1String("label")) {
        QQuickItem *list = item->metaObject()->indexOfMethod("itemAtIndex(int)") >= 0 ? item : firstRepeater(item);
        const bool view = list == item;
        const int count = list ? list->property("count").toInt() : 0;
        const int index = words.value(1) == QLatin1String("last") ? count - 1 : words.value(1).toInt();
        QQuickItem *cell = nullptr;
        if (list) {
            QMetaObject::invokeMethod(list, view ? "itemAtIndex" : "itemAt", Q_RETURN_ARG(QQuickItem *, cell), Q_ARG(int, index));
        }
        item = cell;
    }
    QFile file(out.filePath(QStringLiteral("at")));
    if (!file.open(QIODevice::WriteOnly)) {
        return;
    }
    if (!item) {
        fprintf(stderr, "SHOTS %s: nothing at %s\n", qPrintable(role()), qPrintable(words.join(QLatin1Char(' '))));
        return;
    }
    const QPointF middle = item->mapToScene(QPointF(item->width() / 2, item->height() / 2));
    file.write(QByteArray::number(qRound(middle.x())) + ' ' + QByteArray::number(qRound(middle.y())));
}

// The page's own scrolling: the largest visible Flickable that is not the
// sidebar and has more than it shows.
QObject *pageScroller(QQuickItem *item, QObject *best = nullptr)
{
    if (!item->isVisible()) {
        return best;
    }
    if (item->inherits("QQuickFlickable") && item->objectName() != QLatin1String("sidebar")
        && item->property("contentHeight").toReal() > item->height() + 1
        && (!best || item->width() * item->height() > qobject_cast<QQuickItem *>(best)->width() * qobject_cast<QQuickItem *>(best)->height())) {
        best = item;
    }
    const QList<QQuickItem *> children = item->childItems();
    for (QQuickItem *child : children) {
        best = pageScroller(child, best);
    }
    return best;
}

void run(const QString &command, const QString &argument)
{
    const QDir out(qEnvironmentVariable("SHOTS_OUT"));
    const bool settings = role() == QLatin1String("settings");
    QQuickWindow *window = windowWith(settings ? QStringLiteral("sidebar") : QStringLiteral("searchBar"));
    if (!window) {
        fprintf(stderr, "SHOTS %s: no window for %s\n", qPrintable(role()), qPrintable(command));
        return;
    }
    QQuickItem *sidebar = settings ? findNamed(window->contentItem(), QStringLiteral("sidebar")) : nullptr;
    if (command == QLatin1String("type")) {
        QQuickItem *field = findNamed(window->contentItem(), QStringLiteral("searchBar"));
        for (int i = 1; i <= argument.size(); ++i) {
            QTimer::singleShot(130 * i, field, [field, text = argument.left(i)] {
                field->setProperty("text", text);
            });
        }
    } else if (command == QLatin1String("text")) {
        findNamed(window->contentItem(), QStringLiteral("searchBar"))->setProperty("text", argument);
    } else if (command == QLatin1String("key")) {
        press(window, argument);
    } else if (command == QLatin1String("page") && sidebar) {
        sidebar->setProperty("currentIndex", argument.toInt());
    } else if (command == QLatin1String("pages") && sidebar) {
        QFile file(out.filePath(argument));
        if (file.open(QIODevice::WriteOnly)) {
            const QVariantList pages = sidebar->property("model").toList();
            for (const QVariant &page : pages) {
                file.write(page.toMap().value(QStringLiteral("label")).toString().toUtf8() + '\n');
            }
        }
    } else if (command == QLatin1String("size")) {
        window->resize(argument.section(QLatin1Char('x'), 0, 0).toInt(), argument.section(QLatin1Char('x'), 1, 1).toInt());
    } else if (command == QLatin1String("at")) {
        at(window, argument.split(QLatin1Char(' ')), out);
    } else if (command == QLatin1String("popups")) {
        // A dialog or a popup is an item of the window's overlay.
        int open = 0;
        const QList<QQuickItem *> top = window->contentItem()->parentItem() ? window->contentItem()->parentItem()->childItems()
                                                                            : QList<QQuickItem *>();
        for (QQuickItem *layer : top) {
            if (!layer->inherits("QQuickOverlay")) {
                continue;
            }
            const QList<QQuickItem *> shown = layer->childItems();
            for (QQuickItem *popup : shown) {
                if (popup->isVisible() && popup->opacity() > 0 && popup->width() > 0) {
                    ++open;
                }
            }
        }
        QFile file(out.filePath(QStringLiteral("popups")));
        if (file.open(QIODevice::WriteOnly)) {
            file.write(QByteArray::number(open));
        }
    } else if (command == QLatin1String("menu")) {
        // A Plasma menu is a QMenu: its entries one picks, from the top.
        int place = 0;
        int n = 0;
        if (auto *menu = qobject_cast<QMenu *>(QApplication::activePopupWidget())) {
            const QList<QAction *> actions = menu->actions();
            for (QAction *action : actions) {
                if (action->isSeparator() || !action->isVisible() || !action->isEnabled()) {
                    continue;
                }
                ++n;
                // "New Group…" or "New Group": the dots say a dialog follows.
                const auto bare = [](QString t) {
                    return plain(t).remove(QChar(0x2026)).remove(QStringLiteral("...")).trimmed();
                };
                if (bare(action->text()) == bare(argument)) {
                    place = n;
                    break;
                }
            }
        }
        if (place == 0) {
            QStringList shown;
            if (auto *menu = qobject_cast<QMenu *>(QApplication::activePopupWidget())) {
                const QList<QAction *> actions = menu->actions();
                for (QAction *action : actions) {
                    shown << plain(action->text());
                }
            }
            fprintf(stderr, "SHOTS no menu entry \"%s\" in: %s\n", qPrintable(argument), qPrintable(shown.join(QStringLiteral(" | "))));
        }
        QFile file(out.filePath(QStringLiteral("menu")));
        if (file.open(QIODevice::WriteOnly)) {
            file.write(QByteArray::number(place));
        }
    } else if (command == QLatin1String("close")) {
        window->close();
    } else if (command == QLatin1String("scroll")) {
        QObject *scroller = pageScroller(window->contentItem());
        bool moved = false;
        if (scroller) {
            const qreal height = scroller->property("height").toReal();
            const qreal end = scroller->property("contentHeight").toReal() - height;
            const qreal before = scroller->property("contentY").toReal();
            const qreal to = std::min(argument.toInt() * height * 0.85, end);
            scroller->setProperty("contentY", to);
            moved = to > before + 1;
        }
        QFile file(out.filePath(QStringLiteral("scrolled")));
        if (file.open(QIODevice::WriteOnly)) {
            file.write(moved ? "1" : "0");
        }
    } else if (command == QLatin1String("grab")) {
        window->grabWindow().save(out.filePath(argument));
    } else {
        fprintf(stderr, "SHOTS cannot %s\n", qPrintable(command));
    }
}

void poll()
{
    QFile file(qEnvironmentVariable("SHOTS_COMMAND") + QLatin1Char('.') + role());
    if (!file.open(QIODevice::ReadOnly)) {
        return;
    }
    const QString line = QString::fromUtf8(file.readAll()).remove(QLatin1Char('\n'));
    file.close();
    run(line.section(QLatin1Char(' '), 0, 0), line.section(QLatin1Char(' '), 1));
    file.remove();
}

void start()
{
    auto *timer = new QTimer(qApp);
    QObject::connect(timer, &QTimer::timeout, qApp, &poll);
    timer->start(100);
}
}

Q_COREAPP_STARTUP_FUNCTION(start)
