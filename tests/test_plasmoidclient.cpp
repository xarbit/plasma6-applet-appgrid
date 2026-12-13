/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    PlasmoidClient: an applet-hosted client pins in-process, and the
    settings' button target follows the plasmoid they were opened from. The
    D-Bus side needs a center plasmoid on the bus and is not exercised.
*/

#include "appgridconstants.h"
#include "appgridfiles.h"
#include "plasmoidclient.h"

#include <QDBusConnection>
#include <QSignalSpy>
#include <QTest>

class TestPlasmoidClient : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void inProcessPinEmitsRequest()
    {
        PlasmoidClient client;
        client.setInProcessPin(true);
        QSignalSpy requested(&client, &PlasmoidClient::addToTaskManagerRequested);

        client.addToTaskManager(QStringLiteral("/usr/share/applications/org.kde.kate.desktop"));
        QCOMPARE(requested.count(), 1);
        QCOMPARE(requested.at(0).at(0).toString(), QStringLiteral("/usr/share/applications/org.kde.kate.desktop"));
        QVERIFY(client.canPinToTaskManager());

        client.addToTaskManager(QString());
        QCOMPARE(requested.count(), 1);
    }

    void buttonTargetFollowsOrigin()
    {
        PlasmoidClient client;
        QSignalSpy changed(&client, &PlasmoidClient::buttonTargetChanged);
        // Launched from a terminal: no plasmoid, no button to edit.
        QVERIFY(!client.canConfigureButton());

        client.setButtonTargetId(QStringLiteral("42"));
        QCOMPARE(changed.count(), 1);
        client.setButtonTargetId(QStringLiteral("42"));
        QCOMPARE(changed.count(), 1);

        client.setButtonTargetId(QString());
        QCOMPARE(changed.count(), 2);
        QVERIFY(!client.canConfigureButton());
    }

    // An id that is not an applet's number targets nothing (D14-DS).
    void aBadIdTargetsNothing()
    {
        PlasmoidClient client;
        QSignalSpy changed(&client, &PlasmoidClient::buttonTargetChanged);
        client.setButtonTargetId(QStringLiteral("not a path"));
        client.setButtonTargetId(QStringLiteral("../42"));
        QCOMPARE(changed.count(), 0);
        QVERIFY(!client.canConfigureButton());
        client.setButtonAppearance({{QStringLiteral("menuLabel"), QStringLiteral("x")}}); // no target: no call
    }

    // Only the button's keys, each of its type, reach plasmashell (D14-DS).
    void onlyTheButtonIsAccepted()
    {
        const QVariantMap accepted = AppGridFiles::acceptedButtonAppearance({
            {QStringLiteral("menuLabel"), QStringLiteral("Apps")},
            {QStringLiteral("useCustomButtonImage"), true},
            {QStringLiteral("icon"), 7},
            {QStringLiteral("gridColumns"), QStringLiteral("9")},
        });
        QCOMPARE(accepted.keys(), (QStringList{QStringLiteral("menuLabel"), QStringLiteral("useCustomButtonImage")}));
    }

    // The target widget removed while another keeps the service name: the
    // first fetch finds no object there and drops the target (D4-MI).
    void aVanishedTargetIsDropped()
    {
        if (!qEnvironmentVariableIsSet("APPGRID_TEST_PRIVATE_BUS")) {
            QSKIP("needs a session bus: run through run-with-activities.sh (private bus, throwaway home)");
        }
        auto other = QDBusConnection::connectToBus(QDBusConnection::SessionBus, QStringLiteral("other-widget"));
        QVERIFY(other.registerService(AppGrid::PlasmoidDbus::Service));
        PlasmoidClient client;
        client.setButtonTargetId(QStringLiteral("99"));
        QVERIFY(client.canConfigureButton());
        QSignalSpy changed(&client, &PlasmoidClient::buttonTargetChanged);
        client.requestButtonAppearance();
        QTRY_COMPARE(changed.count(), 1);
        QVERIFY(!client.canConfigureButton());
        other.unregisterService(AppGrid::PlasmoidDbus::Service);
        QDBusConnection::disconnectFromBus(QStringLiteral("other-widget"));
    }

    void noTargetFetchesNothing()
    {
        PlasmoidClient client;
        QSignalSpy changed(&client, &PlasmoidClient::buttonAppearanceChanged);
        client.requestButtonAppearance();
        QVERIFY(client.buttonAppearance().isEmpty());
        QCOMPARE(changed.count(), 0);
    }
};

QTEST_GUILESS_MAIN(TestPlasmoidClient)
#include "test_plasmoidclient.moc"
