/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    The panel launcher shares the daemon's settings (appgridrc) and follows
    every save the daemon makes, as another process writing the file.
*/

#include "appgridconfig.h"
#include "configsync.h"
#include "sharedsettings.h"

#include <KConfig>
#include <KConfigGroup>
#include <QFile>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTest>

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

    void reloadTakesInAMigration()
    {
        SharedSettings settings;
        KConfig migration(QStringLiteral("appgridrc"), KConfig::SimpleConfig);
        migration.group(QStringLiteral("General")).writeEntry("gridRows", 7);
        QVERIFY(ConfigSync::now(migration));
        settings.reload();
        QCOMPARE(settings.config()->gridRows(), 7);
    }

    void cleanupTestCase()
    {
        QFile::remove(QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + QStringLiteral("/appgridrc"));
    }
};

QTEST_GUILESS_MAIN(TestSharedSettings)
#include "test_sharedsettings.moc"
