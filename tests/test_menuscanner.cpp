/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    MenuScanner::entryFor: which desktop entries become apps. Exec is
    optional when an entry is D-Bus activatable (Desktop Entry Spec), so such
    an app must be listed; an entry with neither, or hidden with NoDisplay,
    must not.
*/

#include "menu/menuscanner.h"

#include <KService>
#include <QFile>
#include <QTemporaryDir>
#include <QTest>

class TestMenuScanner : public QObject
{
    Q_OBJECT

private:
    QTemporaryDir m_dir;

    KService::Ptr serviceFrom(const QString &id, const QByteArray &body)
    {
        const QString path = m_dir.filePath(id);
        QFile file(path);
        if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
            return {};
        }
        file.write("[Desktop Entry]\nType=Application\nName=" + id.toUtf8() + "\n" + body);
        file.close();
        return KService::Ptr(new KService(path));
    }

private Q_SLOTS:
    void dbusActivatableWithoutExecIsListed()
    {
        const auto service = serviceFrom(QStringLiteral("dbus-only.desktop"), "DBusActivatable=true\n");
        QVERIFY(service && service->exec().isEmpty());
        QVERIFY(MenuScanner::entryFor(service, QString()).has_value());
    }

    void noExecAndNotActivatableIsNotListed()
    {
        const auto service = serviceFrom(QStringLiteral("no-exec.desktop"), QByteArray());
        QVERIFY(!MenuScanner::entryFor(service, QString()).has_value());
    }

    // An app's category is its top-level group's key, at any depth; at the
    // menu's root, "Other" (the KDE menu's categories are the only ones).
    void theCategoryIsTheTopLevelFolder()
    {
        QCOMPARE(MenuScanner::categoryOf(QStringLiteral("Games/")), QStringLiteral("Games"));
        QCOMPARE(MenuScanner::categoryOf(QStringLiteral("Games/Arcade/")), QStringLiteral("Games"));
        QCOMPARE(MenuScanner::categoryOf(QString()), QStringLiteral("Other"));
        // The start category after a move (K5): the one its group is in now,
        // where it was that group; else as it was.
        QCOMPARE(MenuScanner::categoryAfterMove(QStringLiteral("Games"), QStringLiteral("Games/"), QStringLiteral("Utilities/Games/")),
                 QStringLiteral("Utilities"));
        QCOMPARE(MenuScanner::categoryAfterMove(QStringLiteral("Games"), QStringLiteral("Games/Arcade/"), QStringLiteral("Office/Arcade/")),
                 QStringLiteral("Games"));
        QCOMPARE(MenuScanner::categoryAfterMove(QStringLiteral("Office"), QStringLiteral("Games/"), QStringLiteral("Utilities/Games/")),
                 QStringLiteral("Office"));
        QCOMPARE(MenuScanner::categoryAfterMove(QStringLiteral("Games"), QStringLiteral("Games/"), QStringLiteral("Games-2/")), QStringLiteral("Games-2"));
        const auto service = serviceFrom(QStringLiteral("grouped.desktop"), "Exec=true\n");
        QCOMPARE(MenuScanner::entryFor(service, QStringLiteral("Games/Arcade/"))->categories, QStringList{QStringLiteral("Games")});
        QCOMPARE(MenuScanner::entryFor(service, QString())->categories, QStringList{QStringLiteral("Other")});
    }

    // The root apps join a top-level folder captioned like their category,
    // rather than show a second tab of the same name (A12-DS); with none,
    // they keep "Other".
    void rootAppsJoinTheirNamesakeFolder()
    {
        AppEntry root;
        root.folders = {QString()};
        root.categories = {QStringLiteral("Other")};
        AppEntry nested;
        nested.folders = {QStringLiteral("Games/")};
        nested.categories = {QStringLiteral("Games")};
        MenuScanner::RawScan scan;
        scan.folders = {{QStringLiteral("Games/"), QStringLiteral("Games"), QString()},
                        {QStringLiteral("Games/Misc/"), MenuScanner::rootCategoryLabel(), QString()}};
        scan.occurrences = {root, nested};
        MenuScanner::shareRootCategory(scan);
        QCOMPARE(scan.occurrences.at(0).categories, QStringList{QStringLiteral("Other")}); // a subfolder is no category
        scan.folders.append({QStringLiteral("Misc/"), MenuScanner::rootCategoryLabel(), QString()});
        MenuScanner::shareRootCategory(scan);
        QCOMPARE(scan.occurrences.at(0).categories, QStringList{QStringLiteral("Misc")});
        QCOMPARE(scan.occurrences.at(1).categories, QStringList{QStringLiteral("Games")});
    }

    void plainAppIsListedAndNoDisplayIsNot()
    {
        QVERIFY(MenuScanner::entryFor(serviceFrom(QStringLiteral("plain.desktop"), "Exec=true\n"), QString()).has_value());
        QVERIFY(!MenuScanner::entryFor(serviceFrom(QStringLiteral("hidden.desktop"), "Exec=true\nNoDisplay=true\n"), QString()).has_value());
    }
};

QTEST_GUILESS_MAIN(TestMenuScanner)

#include "test_menuscanner.moc"
