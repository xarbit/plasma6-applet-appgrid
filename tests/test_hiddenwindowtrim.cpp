/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    The daemon's window draws again after its scene was let go while hidden,
    and keeps it at the next hide. That the memory really goes is measured, not
    tested: the offscreen renderer has nothing to let go of.
*/

#include "standalone/hiddenwindowtrim.h"

#include <QQuickWindow>
#include <QTest>

class TestHiddenWindowTrim : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void theWindowDrawsAgainAndKeepsItsSceneAtTheNextHide()
    {
        QQuickWindow window;
        window.setColor(Qt::red);
        window.resize(20, 20);
        HiddenWindowTrim trimmer(&window);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        QCOMPARE(window.grabWindow().pixelColor(10, 10), QColor(Qt::red));

        window.hide();
        trimmer.trim();
        // Not persistent, Qt lets go at every hide, and a quick reopen pays.
        QVERIFY(window.isPersistentSceneGraph());
        QVERIFY(window.isPersistentGraphics());

        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        QCOMPARE(window.grabWindow().pixelColor(10, 10), QColor(Qt::red));
    }
};

QTEST_MAIN(TestHiddenWindowTrim)
#include "test_hiddenwindowtrim.moc"
