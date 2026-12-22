/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Whether the launcher starts at login: by default only where Plasma's
    layout has a Launcher widget - a Panel widget's launcher is its own popup.
*/

#include "standalone/loginstart.h"
#include "state/configsync.h"

#include <KConfig>
#include <KConfigGroup>

#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>
#include <QWindow>

class TestLoginStart : public QObject
{
    Q_OBJECT

private:
    // A layout with a panel holding the widgets @p plugins.
    static void layout(KConfig &appletsrc, const QStringList &plugins)
    {
        KConfigGroup panel = appletsrc.group(QStringLiteral("Containments")).group(QStringLiteral("2"));
        panel.writeEntry("plugin", "org.kde.panel");
        int id = 10;
        for (const QString &plugin : plugins) {
            panel.group(QStringLiteral("Applets")).group(QString::number(id++)).writeEntry("plugin", plugin);
        }
        ConfigSync::now(appletsrc);
    }

private Q_SLOTS:
    void startsWhereALauncherWidgetIs_data()
    {
        QTest::addColumn<QStringList>("widgets");
        QTest::addColumn<int>("mode");
        QTest::addColumn<bool>("starts");
        const QStringList launcher{QStringLiteral("org.kde.plasma.digitalclock"), QStringLiteral("dev.xarbit.appgrid.launcher")};
        const QStringList panelOnly{QStringLiteral("dev.xarbit.appgrid.panel")};
        QTest::newRow("a Launcher widget") << launcher << int(LoginStart::WithLauncherWidget) << true;
        QTest::newRow("one from before 2.0") << QStringList{QStringLiteral("dev.xarbit.appgrid")} << int(LoginStart::WithLauncherWidget) << true;
        QTest::newRow("a Panel widget only") << panelOnly << int(LoginStart::WithLauncherWidget) << false;
        QTest::newRow("none") << QStringList{} << int(LoginStart::WithLauncherWidget) << false;
        QTest::newRow("always") << panelOnly << int(LoginStart::Always) << true;
        QTest::newRow("never") << launcher << int(LoginStart::Never) << false;
        QTest::newRow("a value from elsewhere: the default") << launcher << 7 << true;
    }

    void startsWhereALauncherWidgetIs()
    {
        QFETCH(QStringList, widgets);
        QFETCH(int, mode);
        QFETCH(bool, starts);
        QTemporaryDir dir;
        KConfig appletsrc(dir.filePath(QStringLiteral("appletsrc")), KConfig::SimpleConfig);
        layout(appletsrc, widgets);
        QCOMPARE(LoginStart::wanted(mode, appletsrc), starts);
        // Started anyway (by a widget, or Always then changed): it may stay
        // unless it was for a Launcher widget and none is left.
        QCOMPARE(LoginStart::mayStay(mode, appletsrc), mode != LoginStart::WithLauncherWidget || starts);
    }

    // The daemon, started only to be ready, leaves once no Launcher widget is
    // left in Plasma's layout - not after its window was shown.
    void leavesWhenTheLauncherWidgetGoes_data()
    {
        QTest::addColumn<QString>("widget");
        QTest::addColumn<bool>("shown");
        QTest::addColumn<bool>("leaves");
        QTest::newRow("swapped for the Panel widget") << QStringLiteral("dev.xarbit.appgrid.panel") << false << true;
        QTest::newRow("still a Launcher widget") << QStringLiteral("dev.xarbit.appgrid.launcher") << false << false;
        QTest::newRow("used meanwhile") << QStringLiteral("dev.xarbit.appgrid.panel") << true << false;
    }

    void leavesWhenTheLauncherWidgetGoes()
    {
        QFETCH(QString, widget);
        QFETCH(bool, shown);
        QFETCH(bool, leaves);
        QStandardPaths::setTestModeEnabled(true);
        const QString path =
            QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + QStringLiteral("/plasma-org.kde.plasma.desktop-appletsrc");
        QFile::remove(path);
        QWindow window;
        int left = 0;
        auto *watch = new LoginStartWatch(&window, [&left] {
            ++left;
        });
        watch->setDelay(50);
        if (shown) {
            window.show();
            window.hide();
        }
        KConfig appletsrc(path, KConfig::SimpleConfig);
        layout(appletsrc, {widget});
        if (leaves) {
            QTRY_COMPARE_WITH_TIMEOUT(left, 1, 5000);
        } else {
            QTest::qWait(1000);
            QCOMPARE(left, 0);
        }
        QFile::remove(path);
    }
};

QTEST_MAIN(TestLoginStart)
#include "test_loginstart.moc"
