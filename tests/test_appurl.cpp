/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    AppUrl: adding the applications: scheme to an app id, and only to one.
*/

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QTest>

#include "apps/appurl.h"
#include "favorites/favoriteid.h"

using namespace AppUrl;

class TestAppUrl : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void toFavoriteId_prefixesAppsKeepsTheRest()
    {
        // Bare app storage id → gets the applications: scheme.
        QCOMPARE(toFavoriteId(QStringLiteral("org.kde.dolphin.desktop")), QStringLiteral("applications:org.kde.dolphin.desktop"));
        // An app action id (carries a query, no scheme) still prefixes.
        QCOMPARE(toFavoriteId(QStringLiteral("org.kde.spectacle.desktop?action=Record")),
                 QStringLiteral("applications:org.kde.spectacle.desktop?action=Record"));
        // Already-schemed ids are untouched.
        QCOMPARE(toFavoriteId(QStringLiteral("applications:org.kde.dolphin.desktop")), QStringLiteral("applications:org.kde.dolphin.desktop"));
        QCOMPARE(toFavoriteId(QStringLiteral("preferred://browser")), QStringLiteral("preferred://browser"));
        // A file favourite is stored as a bare path — it must NOT be prefixed,
        // or isFavorite/remove never match the stored row.
        QCOMPARE(toFavoriteId(QStringLiteral("/home/u/pic.png")), QStringLiteral("/home/u/pic.png"));
    }

    // The table favoriteid.js is tested against too: the two spellings of
    // the rule agree on every case in it (review 2026-12-14, E10-DS).
    void theSharedTableHoldsHere()
    {
        QFile file(QStringLiteral(APPGRID_SOURCE_DIR "/tests/qml/favoriteid_cases.js"));
        QVERIFY(file.open(QIODevice::ReadOnly));
        const QByteArray text = file.readAll();
        const QJsonArray cases = QJsonDocument::fromJson(text.mid(text.indexOf("var cases = [") + 12)).array();
        QVERIFY(cases.size() > 5);
        for (const QJsonValue &value : cases) {
            const QJsonObject c = value.toObject();
            const QString in = c.value(QStringLiteral("in")).toString();
            QCOMPARE(toFavoriteId(in), c.value(QStringLiteral("prefixed")).toString());
            QCOMPARE(stripScheme(in), c.value(QStringLiteral("stripped")).toString());
            QCOMPARE(FavoriteId::isDocument(in), c.value(QStringLiteral("isDocument")).toBool());
        }
    }

    // What the plasmoid's D-Bus pin method accepts: the shape of a .desktop
    // file by absolute path, nothing else a caller might send - and without
    // touching the file (plasmashell's GUI thread; review 2026-12-14, D8-DS).
    void isDesktopFile_onlyAbsoluteDesktopFiles()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString app = dir.filePath(QStringLiteral("app.desktop"));
        QFile file(app);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.close();
        const QString other = dir.filePath(QStringLiteral("app.sh"));
        QFile script(other);
        QVERIFY(script.open(QIODevice::WriteOnly));
        script.close();

        QVERIFY(isDesktopFile(app));
        QVERIFY(!isDesktopFile(other));
        // Not stat()ed: a missing file has the shape (the Task Manager
        // resolves it), and so does one on a dead mount, without a hang.
        QVERIFY(isDesktopFile(dir.filePath(QStringLiteral("gone.desktop"))));
        QVERIFY(!isDesktopFile(dir.path() + QStringLiteral("/a/../b.desktop")));
        QVERIFY(!isDesktopFile(QStringLiteral("app.desktop")));
        QVERIFY(!isDesktopFile(QStringLiteral("applications:app.desktop")));
        QVERIFY(!isDesktopFile(dir.path() + QStringLiteral("/sub.desktop/..")));
        QVERIFY(!isDesktopFile(QString()));
    }
};

QTEST_GUILESS_MAIN(TestAppUrl)
#include "test_appurl.moc"
