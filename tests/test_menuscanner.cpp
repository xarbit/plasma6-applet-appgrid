/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    MenuScanner::entryFor: which desktop entries become apps. Exec is
    optional when an entry is D-Bus activatable (Desktop Entry Spec), so such
    an app must be listed; an entry with neither, or hidden with NoDisplay,
    must not.
*/

#include "menuscanner.h"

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
        QVERIFY(MenuScanner::entryFor(service, QString(), QString()).has_value());
    }

    void noExecAndNotActivatableIsNotListed()
    {
        const auto service = serviceFrom(QStringLiteral("no-exec.desktop"), QByteArray());
        QVERIFY(!MenuScanner::entryFor(service, QString(), QString()).has_value());
    }

    // An app's category is its top-level group; at the menu's root, "Other"
    // (translated) - the KDE menu's categories are the only ones.
    void theCategoryIsTheTopLevelGroup()
    {
        const auto service = serviceFrom(QStringLiteral("grouped.desktop"), "Exec=true\n");
        QCOMPARE(MenuScanner::entryFor(service, QStringLiteral("Spiele"), QStringLiteral("Games/"))->categories, QStringList{QStringLiteral("Spiele")});
        QCOMPARE(MenuScanner::entryFor(service, QString(), QString())->categories, QStringList{MenuScanner::rootCategoryLabel()});
    }

    void plainAppIsListedAndNoDisplayIsNot()
    {
        QVERIFY(MenuScanner::entryFor(serviceFrom(QStringLiteral("plain.desktop"), "Exec=true\n"), QString(), QString()).has_value());
        QVERIFY(!MenuScanner::entryFor(serviceFrom(QStringLiteral("hidden.desktop"), "Exec=true\nNoDisplay=true\n"), QString(), QString()).has_value());
    }
};

QTEST_GUILESS_MAIN(TestMenuScanner)

#include "test_menuscanner.moc"
