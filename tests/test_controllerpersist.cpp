/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    A favourites reorder in the launcher reaches appgridrc: the controller's
    grouped model, launch state store and file, wired as the daemon wires
    them. Runs through run-with-activities.sh (private bus, throwaway home).
*/

#include "appgridcontroller.h"
#include "favoritesgroupedmodel.h"
#include "launchstatestore.h"

#include <KConfig>
#include <KConfigGroup>
#include <QStandardPaths>
#include <QTest>

class TestControllerPersist : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase()
    {
        if (!qEnvironmentVariableIsSet("APPGRID_TEST_PRIVATE_BUS")) {
            QSKIP("talks to kactivitymanagerd: run through run-with-activities.sh");
        }
        // The layout the user had: two folders, then two apps.
        KConfig rc(QStringLiteral("appgridrc"), KConfig::SimpleConfig);
        KConfigGroup general = rc.group(QStringLiteral("General"));
        general.writeEntry("favoriteFolders",
                           QStringList{QStringLiteral("{\"id\":\"f1\",\"members\":[\"c.desktop\"],\"name\":\"One\"}"),
                                       QStringLiteral("{\"id\":\"f2\",\"members\":[\"d.desktop\"],\"name\":\"Two\"}")});
        general.writeEntry("favoriteLayout", QStringList{QStringLiteral("folder:f1"), QStringLiteral("folder:f2"), QStringLiteral("app:a.desktop")});
        QVERIFY(rc.sync());
    }

    void reorderReachesTheFile()
    {
        AppGridController controller;
        FavoritesGroupedModel *grouped = controller.favoritesGroupedModel();
        grouped->setFavorites({QStringLiteral("a.desktop"), QStringLiteral("c.desktop"), QStringLiteral("d.desktop")});
        QCOMPARE(grouped->favoriteLayout(), (QStringList{QStringLiteral("folder:f1"), QStringLiteral("folder:f2"), QStringLiteral("app:a.desktop")}));
        // The app between the two folders.
        QVERIFY(grouped->moveEntry(2, 1));
        const QStringList moved{QStringLiteral("folder:f1"), QStringLiteral("app:a.desktop"), QStringLiteral("folder:f2")};
        QCOMPARE(grouped->favoriteLayout(), moved);
        QTest::qWait(1500);
        KConfig rc(QStringLiteral("appgridrc"), KConfig::SimpleConfig);
        QCOMPARE(rc.group(QStringLiteral("General")).readEntry("favoriteLayout", QStringList()), moved);
    }
};

QTEST_MAIN(TestControllerPersist)
#include "test_controllerpersist.moc"
