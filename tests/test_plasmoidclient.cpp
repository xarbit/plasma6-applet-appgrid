/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    PlasmoidClient: an applet-hosted client pins in-process, and the
    settings' button target follows the plasmoid they were opened from. The
    D-Bus side needs a center plasmoid on the bus and is not exercised.
*/

#include "common/appgridfiles.h"
#include "common/dbusnames.h"
#include "state/widgetsettings.h"
#include "system/plasmoidclient.h"

#include <QDBusConnection>
#include <QRegularExpression>
#include <QScopeGuard>
#include <QSignalSpy>
#include <QTest>

// A widget on the bus, as the daemon sees it: it answers with its settings.
class FakeWidget : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "dev.xarbit.appgrid.Plasmoid")

public:
    explicit FakeWidget(const QString &variant)
        : m_variant(variant)
    {
    }

public Q_SLOTS:
    Q_SCRIPTABLE QVariantMap buttonAppearance() const
    {
        QVariantMap settings{{QStringLiteral("icon"), QStringLiteral("start-here-kde")}};
        if (!m_variant.isEmpty()) {
            settings.insert(AppGridFiles::variantKey(), m_variant);
            settings.insert(AppGridFiles::formFactorKey(), 3); // Plasma::Types::Vertical
        }
        // It takes the label it is sent, nothing else (as a widget drops
        // what it does not accept).
        if (received.contains(QStringLiteral("menuLabel"))) {
            settings.insert(QStringLiteral("menuLabel"), received.value(QStringLiteral("menuLabel")));
        }
        return settings;
    }
    Q_SCRIPTABLE void setButtonAppearance(const QVariantMap &values)
    {
        received = values;
    }

public:
    QVariantMap received;

private:
    const QString m_variant;
};

class TestPlasmoidClient : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    // The target widget says which variant it is, with its settings: the
    // window hides the launcher-window-only settings for a Panel widget, and
    // names the widget in its title.
    void theTargetWidgetSaysItsVariant()
    {
        if (!qEnvironmentVariableIsSet("APPGRID_TEST_PRIVATE_BUS")) {
            QSKIP("needs a session bus: run through run-with-activities.sh (private bus, throwaway home)");
        }
        auto other = QDBusConnection::connectToBus(QDBusConnection::SessionBus, QStringLiteral("panel-widget"));
        QVERIFY(other.registerService(AppGrid::PlasmoidDbus::Service));
        FakeWidget panel(QStringLiteral("panel"));
        FakeWidget old{QString()}; // a widget from before the variant was reported
        QVERIFY(other.registerObject(AppGrid::PlasmoidDbus::pathFor(QStringLiteral("41")), &panel, QDBusConnection::ExportScriptableSlots));
        QVERIFY(other.registerObject(AppGrid::PlasmoidDbus::pathFor(QStringLiteral("42")), &old, QDBusConnection::ExportScriptableSlots));

        PlasmoidClient client;
        QSignalSpy settings(&client, &PlasmoidClient::widgetSettingsChanged);
        client.setTargetWidget(QStringLiteral("41"));
        QCOMPARE(client.targetWidgetId(), QStringLiteral("41"));
        QVERIFY(!client.targetWidgetIsPanel()); // not known before the reply
        // Nothing to edit or send until the widget has answered (review
        // 2026-12-15, D2-OP).
        QVERIFY(!client.widgetSettingsKnown());
        settings.clear();
        client.requestWidgetSettings();
        QTRY_COMPARE(settings.count(), 1);
        QVERIFY(client.widgetSettingsKnown());
        QVERIFY(client.targetWidgetIsPanel());
        // Its form factor comes along: the label field knows a vertical panel
        // (review 2026-12-14, F18-DS).
        QCOMPARE(client.targetWidgetFormFactor(), 3);

        client.setTargetWidget(QStringLiteral("42"));
        QVERIFY(!client.targetWidgetIsPanel()); // the last widget's variant is gone
        QVERIFY(!client.widgetSettingsKnown()); // and what it said
        settings.clear();
        client.requestWidgetSettings();
        QTRY_COMPARE(settings.count(), 1);
        QVERIFY(!client.targetWidgetIsPanel());
        QCOMPARE(client.targetWidgetFormFactor(), 0); // an older widget says nothing

        client.setTargetWidget(QString()); // a terminal --configure
        QVERIFY(client.targetWidgetId().isEmpty());

        // Retargeted while the first widget's reply is on its way: that reply
        // answers the old target and must not fill the new one (review
        // 2026-12-14, D3-DS).
        client.setTargetWidget(QStringLiteral("41"));
        client.requestWidgetSettings();
        client.setTargetWidget(QStringLiteral("42"));
        QTest::qWait(300);
        QVERIFY2(!client.targetWidgetIsPanel(), "widget 41's reply was applied to widget 42");
        QCOMPARE(client.targetWidgetId(), QStringLiteral("42"));
        other.unregisterService(AppGrid::PlasmoidDbus::Service);
        QDBusConnection::disconnectFromBus(QStringLiteral("panel-widget"));
    }

    // Apply shows what it sent at once: the window re-reads the widget's
    // settings right after, and they were the old ones until the widget
    // answered a new request - a flash of the old values (review 2026-12-15,
    // D10-SO). A call the widget refuses is logged, not dropped unseen
    // (D4-SO).
    void appliedSettingsShowAtOnce()
    {
        if (!qEnvironmentVariableIsSet("APPGRID_TEST_PRIVATE_BUS")) {
            QSKIP("needs a session bus: run through run-with-activities.sh (private bus, throwaway home)");
        }
        auto other = QDBusConnection::connectToBus(QDBusConnection::SessionBus, QStringLiteral("apply-widget"));
        QVERIFY(other.registerService(AppGrid::PlasmoidDbus::Service));
        FakeWidget widget{QString()};
        QVERIFY(other.registerObject(AppGrid::PlasmoidDbus::pathFor(QStringLiteral("41")), &widget, QDBusConnection::ExportScriptableSlots));

        PlasmoidClient client;
        QSignalSpy settings(&client, &PlasmoidClient::widgetSettingsChanged);
        client.setTargetWidget(QStringLiteral("41"));
        client.requestWidgetSettings();
        QTRY_VERIFY(client.widgetSettingsKnown());
        settings.clear();
        client.setWidgetSettings({{QStringLiteral("menuLabel"), QStringLiteral("Apps")}});
        QCOMPARE(client.widgetSettings().value(QStringLiteral("menuLabel")).toString(), QStringLiteral("Apps"));
        QCOMPARE(client.widgetSettings().value(QStringLiteral("icon")).toString(), QStringLiteral("start-here-kde"));
        QCOMPARE(settings.count(), 1);
        QTRY_COMPARE(widget.received.value(QStringLiteral("menuLabel")).toString(), QStringLiteral("Apps"));

        // What the widget did not take is not kept: once it has answered,
        // its own settings again (review of stage 3, 2026-12-16).
        client.setWidgetSettings({{QStringLiteral("menuLabel"), QStringLiteral("Start")}, {QStringLiteral("icon"), QStringLiteral("refused")}});
        QCOMPARE(client.widgetSettings().value(QStringLiteral("icon")).toString(), QStringLiteral("refused"));
        QTRY_COMPARE(client.widgetSettings().value(QStringLiteral("icon")).toString(), QStringLiteral("start-here-kde"));
        QCOMPARE(client.widgetSettings().value(QStringLiteral("menuLabel")).toString(), QStringLiteral("Start"));

        client.setTargetWidget(QStringLiteral("43")); // no such widget
        QTest::ignoreMessage(QtWarningMsg, QRegularExpression(QStringLiteral("refused setButtonAppearance")));
        client.setWidgetSettings({{QStringLiteral("menuLabel"), QStringLiteral("x")}});
        QTest::qWait(300);
        other.unregisterService(AppGrid::PlasmoidDbus::Service);
        QDBusConnection::disconnectFromBus(QStringLiteral("apply-widget"));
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
        QSignalSpy changed(&client, &PlasmoidClient::targetWidgetChanged);
        // Launched from a terminal: no plasmoid, no button to edit.
        QVERIFY(!client.hasTargetWidget());

        client.setTargetWidget(QStringLiteral("42"));
        QCOMPARE(changed.count(), 1);
        client.setTargetWidget(QStringLiteral("42"));
        QCOMPARE(changed.count(), 1);

        client.setTargetWidget(QString());
        QCOMPARE(changed.count(), 2);
        QVERIFY(!client.hasTargetWidget());
    }

    // An id that is not an applet's number targets nothing (D14-DS).
    void aBadIdTargetsNothing()
    {
        PlasmoidClient client;
        QSignalSpy changed(&client, &PlasmoidClient::targetWidgetChanged);
        client.setTargetWidget(QStringLiteral("not a path"));
        client.setTargetWidget(QStringLiteral("../42"));
        QCOMPARE(changed.count(), 0);
        QVERIFY(!client.hasTargetWidget());
        client.setWidgetSettings({{QStringLiteral("menuLabel"), QStringLiteral("x")}}); // no target: no call
    }

    // Only the button's keys, each of its type, reach plasmashell (D14-DS),
    // read into one typed value (review 2026-12-14 second round, R2-DS (Z)).
    void onlyTheButtonIsAccepted()
    {
        const WidgetSettings accepted = WidgetSettings::fromBus({
            {QStringLiteral("menuLabel"), QStringLiteral("Apps")},
            {QStringLiteral("useCustomButtonImage"), true},
            {QStringLiteral("icon"), 7},
            {QStringLiteral("gridColumns"), QStringLiteral("9")},
            {QStringLiteral("globalShortcut"), QStringLiteral("Meta+Alt+A")},
        });
        QCOMPARE(accepted.menuLabel, std::optional<QString>(QStringLiteral("Apps")));
        QCOMPARE(accepted.useCustomButtonImage, std::optional<bool>(true));
        QCOMPARE(accepted.shortcut, std::optional<QString>(QStringLiteral("Meta+Alt+A")));
        QVERIFY(!accepted.icon);
        QCOMPARE(accepted.toBus().keys(), (QStringList{QStringLiteral("globalShortcut"), QStringLiteral("menuLabel"), QStringLiteral("useCustomButtonImage")}));
        QVERIFY(WidgetSettings::fromBus({{QStringLiteral("globalShortcut"), 5}}).isEmpty());
        // No URL for the button's icon or image: Kirigami.Icon would fetch it
        // (review 2026-12-14, Z1-MI). Names and local files pass.
        const WidgetSettings images = WidgetSettings::fromBus({
            {QStringLiteral("icon"), QStringLiteral("https://example.org/i.png")},
            {QStringLiteral("customButtonImage"), QStringLiteral("file:///home/u/i.png")},
        });
        QCOMPARE(images.toBus().keys(), QStringList{QStringLiteral("customButtonImage")});
        QCOMPARE(WidgetSettings::fromBus({{QStringLiteral("icon"), QStringLiteral("start-here-kde")}}).toBus().size(), 1);
    }

    // The typed value has exactly the keys the settings window edits
    // (AppGridFiles::widgetKeys()): a key added on one side only fails here.
    void theTypedValueCoversTheWidgetKeys()
    {
        WidgetSettings all;
        all.icon = QStringLiteral("a");
        all.useCustomButtonImage = false;
        all.customButtonImage = QStringLiteral("/b.png");
        all.menuLabel = QStringLiteral("c");
        all.shortcut = QStringLiteral("Meta+A");
        QStringList keys = all.toBus().keys();
        QStringList expected = AppGridFiles::widgetKeys();
        keys.sort();
        expected.sort();
        QCOMPARE(keys, expected);
        QCOMPARE(WidgetSettings::fromBus(all.toBus()).toBus(), all.toBus());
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
        client.setTargetWidget(QStringLiteral("99"));
        // Known once the bus has answered, without waiting on it (R1-DS (D)).
        QTRY_VERIFY(client.hasTargetWidget());
        QSignalSpy changed(&client, &PlasmoidClient::targetWidgetChanged);
        client.requestWidgetSettings();
        QTRY_COMPARE(changed.count(), 1);
        QVERIFY(!client.hasTargetWidget());
        other.unregisterService(AppGrid::PlasmoidDbus::Service);
        QDBusConnection::disconnectFromBus(QStringLiteral("other-widget"));
    }

    // The target widget swapped by Alternatives for the other variant: the
    // one left is the target; with more than one left, none (#200).
    void aSwappedTargetIsFollowed()
    {
        if (!qEnvironmentVariableIsSet("APPGRID_TEST_PRIVATE_BUS")) {
            QSKIP("needs a session bus: run through run-with-activities.sh (private bus, throwaway home)");
        }
        auto shell = QDBusConnection::connectToBus(QDBusConnection::SessionBus, QStringLiteral("swap-shell"));
        // Gone whatever the outcome: the next test needs the name free.
        const auto release = qScopeGuard([&shell] {
            shell.unregisterService(AppGrid::PlasmoidDbus::Service);
            QDBusConnection::disconnectFromBus(QStringLiteral("swap-shell"));
        });
        QVERIFY(shell.registerService(AppGrid::PlasmoidDbus::Service));
        FakeWidget panel(QStringLiteral("panel"));
        FakeWidget launcher(QStringLiteral("center"));
        FakeWidget another(QStringLiteral("center"));
        QVERIFY(shell.registerObject(AppGrid::PlasmoidDbus::pathFor(QStringLiteral("41")), &panel, QDBusConnection::ExportScriptableSlots));
        PlasmoidClient client;
        client.setTargetWidget(QStringLiteral("41"));
        // Known once the bus has answered (its presence says so too).
        QTRY_VERIFY(client.hasTargetWidget());
        QSignalSpy changed(&client, &PlasmoidClient::targetWidgetChanged);
        // Still there: kept.
        client.followGoneTarget();
        QTest::qWait(200);
        QCOMPARE(changed.count(), 0);
        // Swapped: the one that took its place.
        shell.unregisterObject(AppGrid::PlasmoidDbus::pathFor(QStringLiteral("41")));
        QVERIFY(shell.registerObject(AppGrid::PlasmoidDbus::pathFor(QStringLiteral("57")), &launcher, QDBusConnection::ExportScriptableSlots));
        client.followGoneTarget();
        QTRY_COMPARE(client.targetWidgetId(), QStringLiteral("57"));
        // Gone with two others left: which one is not known, so none.
        shell.unregisterObject(AppGrid::PlasmoidDbus::pathFor(QStringLiteral("57")));
        QVERIFY(shell.registerObject(AppGrid::PlasmoidDbus::pathFor(QStringLiteral("60")), &another, QDBusConnection::ExportScriptableSlots));
        QVERIFY(shell.registerObject(AppGrid::PlasmoidDbus::pathFor(QStringLiteral("61")), &panel, QDBusConnection::ExportScriptableSlots));
        client.followGoneTarget();
        QTRY_COMPARE(client.targetWidgetId(), QString());
    }

    // The helper's presence is followed, never asked on the spot: a plasmoid
    // coming up later turns pinning and the widget's settings on, and says
    // so (review 2026-12-14 second round, R1-DS (D)).
    void theHelperIsFollowed()
    {
        if (!qEnvironmentVariableIsSet("APPGRID_TEST_PRIVATE_BUS")) {
            QSKIP("needs a session bus: run through run-with-activities.sh (private bus, throwaway home)");
        }
        PlasmoidClient client;
        client.setTargetWidget(QStringLiteral("7"));
        QTest::qWait(200); // the bus answered: nobody holds the name
        QVERIFY(!client.canPinToTaskManager());
        QVERIFY(!client.hasTargetWidget());
        QSignalSpy changed(&client, &PlasmoidClient::targetWidgetChanged);
        auto helper = QDBusConnection::connectToBus(QDBusConnection::SessionBus, QStringLiteral("late-widget"));
        QVERIFY(helper.registerService(AppGrid::PlasmoidDbus::Service));
        QTRY_VERIFY(client.canPinToTaskManager());
        QVERIFY(client.hasTargetWidget());
        QVERIFY(changed.count() >= 1);
        helper.unregisterService(AppGrid::PlasmoidDbus::Service);
        QTRY_VERIFY(!client.canPinToTaskManager());
        QDBusConnection::disconnectFromBus(QStringLiteral("late-widget"));
    }

    void noTargetFetchesNothing()
    {
        PlasmoidClient client;
        QSignalSpy changed(&client, &PlasmoidClient::widgetSettingsChanged);
        client.requestWidgetSettings();
        QVERIFY(client.widgetSettings().isEmpty());
        QCOMPARE(changed.count(), 0);
    }
};

QTEST_GUILESS_MAIN(TestPlasmoidClient)
#include "test_plasmoidclient.moc"
