/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    The panel launcher shares the daemon's settings (appgridrc) and follows
    every save the daemon makes, as another process writing the file.
*/

#include "appgridconfig.h"
#include "state/configsync.h"
#include "state/sharedsettings.h"

#include <KConfig>
#include <KConfigGroup>
#include <KConfigWatcher>
#include <QFile>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTest>

#include <memory>

class TestSharedSettings : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase()
    {
        QStandardPaths::setTestModeEnabled(true);
        QFile::remove(QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + QStringLiteral("/appgridrc"));
    }

    void followsASaveFromAnotherWriter()
    {
        SharedSettings settings;
        const int before = settings.config()->gridColumns();
        const int wanted = before + 3;
        QSignalSpy changed(settings.config(), &AppGridConfig::gridColumnsChanged);

        // The daemon's settings window saving (its own config object).
        KConfig daemon(QStringLiteral("appgridrc"), KConfig::SimpleConfig);
        daemon.group(QStringLiteral("General")).writeEntry("gridColumns", wanted);
        QVERIFY(ConfigSync::now(daemon));

        QTRY_COMPARE_WITH_TIMEOUT(settings.config()->gridColumns(), wanted, 5000);
        QVERIFY(changed.count() >= 1);
    }

    // The settings gone before what watches for them (the daemon at quit:
    // its application outlives them): a write is nobody's (review
    // 2026-12-21, D1).
    void nothingIsReadIntoSettingsThatAreGone()
    {
        QObject owner;
        int asked = 0;
        const auto write = [](int columns) {
            KConfig other(QStringLiteral("appgridrc"), KConfig::SimpleConfig);
            other.group(QStringLiteral("General")).writeEntry("gridColumns", columns);
            QVERIFY(ConfigSync::now(other));
        };
        auto config = std::make_unique<AppGridConfig>();
        SharedSettings::follow(config.get(), &owner, [&asked]() {
            ++asked;
            return false;
        });
        write(6);
        QTRY_VERIFY_WITH_TIMEOUT(asked > 0, 5000);
        QTest::qWait(300); // the same write's last signal
        config.reset();
        asked = 0;
        write(8);
        QTest::qWait(1000);
        QCOMPARE(asked, 0);
    }

    void reloadTakesInAMigration()
    {
        SharedSettings settings;
        KConfig migration(QStringLiteral("appgridrc"), KConfig::SimpleConfig);
        migration.group(QStringLiteral("General")).writeEntry("gridRows", 7);
        QVERIFY(ConfigSync::now(migration));
        settings.reload();
        QCOMPARE(settings.config()->gridRows(), 7);
    }

    // A hand-edited value outside what the settings offer reads as the
    // nearest bound, not as a grid of 99 columns (review 2026-12-14,
    // F16-GLM).
    void aValueOutOfRangeReadsAsItsBound()
    {
        SharedSettings settings;
        KConfig edit(QStringLiteral("appgridrc"), KConfig::SimpleConfig);
        edit.group(QStringLiteral("General")).writeEntry("gridColumns", 99);
        edit.group(QStringLiteral("General")).writeEntry("verticalOffset", -500);
        edit.group(QStringLiteral("General")).writeEntry("hoverAnimation", 42);
        QVERIFY(ConfigSync::now(edit));
        settings.reload();
        QCOMPARE(settings.config()->gridColumns(), 10);
        QCOMPARE(settings.config()->verticalOffset(), -100);
        QCOMPARE(settings.config()->hoverAnimation(), 5);
    }

    // The settings pages take a value's range from the settings' own
    // definition, the one place that has it: they spelt it again (review
    // 2026-12-15, F19-SO).
    void theRangesComeFromTheDefinition()
    {
        AppGridConfig config;
        const QVariantMap ranges = SharedSettings::ranges(config);
        const QVariantMap columns = ranges.value(QStringLiteral("gridColumns")).toMap();
        QCOMPARE(columns.value(QStringLiteral("min")).toInt(), 3);
        QCOMPARE(columns.value(QStringLiteral("max")).toInt(), 10);
        QCOMPARE(ranges.value(QStringLiteral("verticalOffset")).toMap().value(QStringLiteral("min")).toInt(), -100);
        QVERIFY(!ranges.contains(QStringLiteral("showCategoryBar"))); // a bool has none
    }

    // The daemon follows the file too - a migration or a hand edit - but not
    // while a save of its own is pending: then its change wins (review
    // 2026-12-13, D2-MI).
    void theDaemonFollowsUnlessItsOwnSaveIsPending()
    {
        AppGridConfig config;
        QObject owner;
        bool savePending = true;
        SharedSettings::follow(&config, &owner, [&savePending]() {
            return !savePending;
        });
        const int mine = config.gridRows();
        KConfig other(QStringLiteral("appgridrc"), KConfig::SimpleConfig);
        other.group(QStringLiteral("General")).writeEntry("gridRows", mine + 2);
        QVERIFY(ConfigSync::now(other));
        QTest::qWait(1500);
        QCOMPARE(config.gridRows(), mine); // its own pending change wins

        savePending = false;
        other.group(QStringLiteral("General")).writeEntry("gridRows", mine + 3);
        QVERIFY(ConfigSync::now(other));
        QTRY_COMPARE_WITH_TIMEOUT(config.gridRows(), mine + 3, 5000);
    }

    // Each save says so, as KDE's settings do, and the daemon reads it at
    // once: the vertical position changed with Apply was the old one at the
    // next open, the file's watch told of it late (owner, 2026-12-23).
    void aSaveSaysSoAndIsReadAtOnce()
    {
        // The notification goes over the session bus: a private one, never
        // the user's, where their AppGrid would hear it.
        if (!qEnvironmentVariableIsSet("APPGRID_TEST_PRIVATE_BUS")) {
            QSKIP("tells of a save on the session bus: run through run-with-activities.sh");
        }
        AppGridConfig reader;
        QObject owner;
        SharedSettings::follow(&reader, &owner);
        // The settings window's: another settings object saving, as Apply.
        AppGridConfig writer;
        const auto told = KConfigWatcher::create(writer.sharedConfig());
        QSignalSpy heard(told.data(), &KConfigWatcher::configChanged);
        const int next = reader.verticalOffset() == 25 ? 50 : 25;
        writer.setVerticalOffset(next);
        QVERIFY(writer.save());
        // It said so: KConfig's notification, of this key.
        QTRY_VERIFY_WITH_TIMEOUT(!heard.isEmpty(), 400);
        QVERIFY(heard.first().at(1).value<QByteArrayList>().contains("verticalOffset"));
        // And it was read at once, far within the file watch's delay.
        QTRY_COMPARE_WITH_TIMEOUT(reader.verticalOffset(), next, 400);
        // The custom actions' saves say so too.
        heard.clear();
        writer.setCustomHeaderActions({QVariantMap{{QStringLiteral("id"), QStringLiteral("custom-1")},
                                                   {QStringLiteral("label"), QStringLiteral("A")},
                                                   {QStringLiteral("command"), QStringLiteral("true")}}});
        QVERIFY(writer.save());
        QTRY_VERIFY_WITH_TIMEOUT(!heard.isEmpty(), 400);
    }

    void cleanupTestCase()
    {
        QFile::remove(QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + QStringLiteral("/appgridrc"));
    }
};

QTEST_GUILESS_MAIN(TestSharedSettings)
#include "test_sharedsettings.moc"
