/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    The daemon's window placement: whose screen it asks for, and how far
    down it hangs.
*/

#include "standalone/windowconfigurator.h"
#include "system/plasmoidclient.h"

#include <QTest>

class TestWindowConfigurator : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    // The window's placement asks the same owner the settings edit: one id,
    // validated once. The placement kept its own copy, never validated
    // (review 2026-12-15, D3-SO = D5-OP).
    void thePlacementAsksTheOneOwner()
    {
        PlasmoidClient client;
        WindowConfigurator placement(QStringLiteral("appgrid-test"));
        placement.setOwner(&client);
        client.setTargetWidget(QStringLiteral("42"));
        QCOMPARE(placement.originPlasmoidId(), QStringLiteral("42"));
        client.setTargetWidget(QStringLiteral("../42"));
        QVERIFY(placement.originPlasmoidId().isEmpty());
    }

    // Centred at 0, the offset a share of the slack to either edge, never
    // above the screen's top (review 2026-12-27, D2-DS).
    void theTopMarginCentresAndOffsets_data()
    {
        QTest::addColumn<int>("screen");
        QTest::addColumn<int>("panel");
        QTest::addColumn<int>("percent");
        QTest::addColumn<int>("margin");
        QTest::newRow("centred") << 1440 << 1000 << 0 << 220;
        QTest::newRow("halfway up") << 1440 << 1000 << -50 << 110;
        QTest::newRow("at the top") << 1440 << 1000 << -100 << 0;
        QTest::newRow("at the bottom") << 1440 << 1000 << 100 << 440;
        QTest::newRow("rounded") << 1080 << 1000 << 33 << 53;
        QTest::newRow("taller than the screen") << 900 << 1000 << 0 << 0;
        QTest::newRow("taller, offset") << 900 << 1000 << 100 << 0;
        QTest::newRow("fits exactly") << 1000 << 1000 << 100 << 0;
    }
    void theTopMarginCentresAndOffsets()
    {
        QFETCH(int, screen);
        QFETCH(int, panel);
        QFETCH(int, percent);
        QFETCH(int, margin);
        QCOMPARE(WindowConfigurator::topMargin(screen, panel, percent), margin);
    }
};

QTEST_MAIN(TestWindowConfigurator)
#include "test_windowconfigurator.moc"
