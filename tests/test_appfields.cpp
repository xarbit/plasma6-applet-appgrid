/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    One vocabulary for "the fields of an app" (AppFields, review 2026-12-14
    second round, R1-A): every model that shows apps serves them under the
    same role ids and names, and the maps built from them carry the same
    keys. A model drifting from it fails here.
*/

#include "apps/appfields.h"
#include "apps/appidsmodel.h"
#include "apps/appmodel.h"
#include "favorites/favoritesgroupedmodel.h"
#include "usage/recentappsmodel.h"

#include <QTest>

class TestAppFields : public QObject
{
    Q_OBJECT

private:
    // Every app role @p roles serves is AppFields' role under its name.
    static void servesTheVocabulary(const QHash<int, QByteArray> &roles, int expectedAppRoles)
    {
        const QHash<int, QByteArray> fields = AppFields::roleNames();
        int appRoles = 0;
        for (auto it = roles.cbegin(); it != roles.cend(); ++it) {
            if (fields.contains(it.key())) {
                QCOMPARE(it.value(), fields.value(it.key()));
                ++appRoles;
            } else {
                QVERIFY2(!fields.values().contains(it.value()), it.value().constData());
            }
        }
        QCOMPARE(appRoles, expectedAppRoles);
    }

private Q_SLOTS:
    void everyModelServesTheVocabulary()
    {
        AppModel apps;
        servesTheVocabulary(apps.roleNames(), int(AppFields::roleNames().size()));
        RecentAppsModel recents;
        servesTheVocabulary(recents.roleNames(), 7);
        struct : FavoritesBackend {
            void link(const FavoriteKey &) override
            {
            }
            void unlink(const FavoriteKey &) override
            {
            }
            void pinToActivities(const FavoriteKey &, const QStringList &) override
            {
            }
        } backend;
        FavoritesStore store(&backend);
        FavoritesGroupedModel grouped(&store);
        servesTheVocabulary(grouped.roleNames(), 7);
    }

    void theMapCarriesTheFields()
    {
        AppFields::Fields fields;
        fields.name = QStringLiteral("Kate");
        fields.icon = QStringLiteral("kate");
        fields.genericName = QStringLiteral("Text Editor");
        const QVariantMap map = AppFields::toMap(fields, QStringLiteral("org.kde.kate.desktop"));
        QCOMPARE(map.value(QStringLiteral("name")).toString(), QStringLiteral("Kate"));
        QCOMPARE(map.value(QStringLiteral("iconName")).toString(), QStringLiteral("kate"));
        QCOMPARE(map.value(QStringLiteral("genericName")).toString(), QStringLiteral("Text Editor"));
        QCOMPARE(map.value(QStringLiteral("storageId")).toString(), QStringLiteral("org.kde.kate.desktop"));
        QStringList keys = map.keys();
        keys.sort();
        QCOMPARE(keys,
                 (QStringList{QStringLiteral("comment"),
                              QStringLiteral("desktopFile"),
                              QStringLiteral("genericName"),
                              QStringLiteral("iconName"),
                              QStringLiteral("installSource"),
                              QStringLiteral("name"),
                              QStringLiteral("storageId")}));
        QCOMPARE(AppFields::value(fields, QStringLiteral("x"), AppFields::Keywords), QVariant());
    }
};

QTEST_GUILESS_MAIN(TestAppFields)

#include "test_appfields.moc"
