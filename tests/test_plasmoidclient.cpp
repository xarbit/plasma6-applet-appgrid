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

#include <KConfig>

#include <QDBusConnection>
#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

class TestPlasmoidClient : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    // The settings window learns from the shell layout whether a Panel widget
    // opened it: that variant registers no D-Bus object to ask.
    void buttonTargetKnowsAPanelWidget()
    {
        QTemporaryDir home;
        QVERIFY(home.isValid());
        qputenv("XDG_CONFIG_HOME", home.path().toUtf8());
        QFile layout(home.path() + QStringLiteral("/") + QString(AppGrid::ShellLayout::AppletsConfig));
        QVERIFY(layout.open(QIODevice::WriteOnly));
        layout.write(
            "[Containments][2]\nplugin=org.kde.panel\n\n"
            "[Containments][2][Applets][41]\nplugin=dev.xarbit.appgrid.panel\n\n"
            "[Containments][7][Applets][42]\nplugin=dev.xarbit.appgrid.center\n");
        layout.close();

        QCOMPARE(PlasmoidClient::appletPlugin(KConfig(layout.fileName(), KConfig::SimpleConfig), QStringLiteral("41")),
                 QStringLiteral("dev.xarbit.appgrid.panel"));
        QVERIFY(PlasmoidClient::appletPlugin(KConfig(layout.fileName(), KConfig::SimpleConfig), QStringLiteral("99")).isEmpty());

        PlasmoidClient client;
        client.setButtonTargetId(QStringLiteral("41"));
        QVERIFY(client.buttonTargetIsPanel());
        QCOMPARE(client.buttonTargetId(), QStringLiteral("41")); // the window title names it
        client.setButtonTargetId(QStringLiteral("42"));
        QVERIFY(!client.buttonTargetIsPanel());
        client.setButtonTargetId(QString()); // a terminal --configure
        QVERIFY(!client.buttonTargetIsPanel());
        QVERIFY(client.buttonTargetId().isEmpty());
        qunsetenv("XDG_CONFIG_HOME");
    }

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
            {QStringLiteral("globalShortcut"), QStringLiteral("Meta+Alt+A")},
        });
        QCOMPARE(accepted.keys(), (QStringList{QStringLiteral("globalShortcut"), QStringLiteral("menuLabel"), QStringLiteral("useCustomButtonImage")}));
        QVERIFY(AppGridFiles::acceptedButtonAppearance({{QStringLiteral("globalShortcut"), 5}}).isEmpty());
    }

    // The widget's shortcut goes as portable text, whatever the language:
    // the applet reads it back as such.
    void theShortcutIsPortableText()
    {
        QCOMPARE(PlasmoidClient::shortcutText(QKeySequence(Qt::META | Qt::ALT | Qt::Key_A)), QStringLiteral("Meta+Alt+A"));
        QCOMPARE(PlasmoidClient::shortcutText(QKeySequence()), QString());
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
