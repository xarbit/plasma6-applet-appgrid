/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Unit tests for HiddenApps: the hidden list and its lookup set.
*/

#include <QTest>

#include "apps/favoriteorder.h"
#include "state/hiddenapps.h"

class TestHiddenApps : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    void hideAddsAndDedups();
    void unhideRemoves();
    void setDetectsNoChange();
    void unhiddenIsGoneThoughListedTwice();
    void favoriteOrderTracksPositions();
};

void TestHiddenApps::hideAddsAndDedups()
{
    HiddenApps h;
    QVERIFY(h.hide(QStringLiteral("a.desktop")));
    QVERIFY(h.isHidden(QStringLiteral("a.desktop")));
    QVERIFY(!h.hide(QStringLiteral("a.desktop"))); // duplicate
    QVERIFY(!h.hide(QString())); // empty
    QCOMPARE(h.list(), QStringList{QStringLiteral("a.desktop")});
    QVERIFY(!h.isHidden(QString()));
}

void TestHiddenApps::unhideRemoves()
{
    HiddenApps h;
    h.set({QStringLiteral("a.desktop"), QStringLiteral("b.desktop")});
    QVERIFY(h.unhide(QStringLiteral("a.desktop")));
    QVERIFY(!h.isHidden(QStringLiteral("a.desktop")));
    QVERIFY(h.isHidden(QStringLiteral("b.desktop")));
    QVERIFY(!h.unhide(QStringLiteral("a.desktop"))); // already gone
}

void TestHiddenApps::setDetectsNoChange()
{
    HiddenApps h;
    QVERIFY(h.set({QStringLiteral("a.desktop")}));
    QVERIFY(!h.set({QStringLiteral("a.desktop")})); // same → no change
    QVERIFY(h.set({QStringLiteral("b.desktop")}));
    QVERIFY(!h.isHidden(QStringLiteral("a.desktop")));
}

// The list as the settings file has it (review 2026-12-21, C3).
void TestHiddenApps::unhiddenIsGoneThoughListedTwice()
{
    HiddenApps h;
    QVERIFY(h.set({QStringLiteral("a.desktop"), QStringLiteral("b.desktop"), QStringLiteral("a.desktop")}));
    QCOMPARE(h.list(), (QStringList{QStringLiteral("a.desktop"), QStringLiteral("b.desktop")}));
    QVERIFY(h.unhide(QStringLiteral("a.desktop")));
    QCOMPARE(h.list(), QStringList{QStringLiteral("b.desktop")});
}

// FavoriteOrder has no test file of its own; it was tested alongside the
// launch state this replaced.
void TestHiddenApps::favoriteOrderTracksPositions()
{
    FavoriteOrder f;
    QVERIFY(f.set({QStringLiteral("a.desktop"), QStringLiteral("b.desktop"), QStringLiteral("c.desktop")}));
    QVERIFY(!f.set(f.list()));
    QVERIFY(f.contains(QStringLiteral("b.desktop")));
    QCOMPARE(f.position(QStringLiteral("a.desktop"), -1), 0);
    QCOMPARE(f.position(QStringLiteral("c.desktop"), -1), 2);
    QCOMPARE(f.position(QStringLiteral("missing"), 999), 999);
}

QTEST_GUILESS_MAIN(TestHiddenApps)
#include "test_hiddenapps.moc"
