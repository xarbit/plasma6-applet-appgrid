/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    The daemon's window placement: whose screen it asks for.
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
};

QTEST_MAIN(TestWindowConfigurator)
#include "test_windowconfigurator.moc"
