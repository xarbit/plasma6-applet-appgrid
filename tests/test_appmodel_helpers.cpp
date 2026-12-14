/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Tests for AppModel pure helpers: mapCategories(). Extracted from
    loadApplications() so it can be unit tested without going through
    KService / KSycoca.
*/

#include <KLocalizedString>
#include <QTest>

#include "appmodel.h"
#include "categorymapping.h"

class TestAppModelHelpers : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    void mapsKnownCategoryToBuiltinBucket();
    void mapsMultipleCategoriesToBucket();
    void unknownCategoriesFallToOther();
    void mapCategoriesIsSorted();
    void emptyInputReturnsOther();
    void categoryKeysAreStable();
    void theCategoryDoesNotFollowTheLanguage();
};

// An app's category is the first of its buckets by the English key, whatever
// the UI language: by the translated label, Graphics;Utility was "Grafik" in
// English order but "Dienstprogramme" in German (review 2026-12-14, A4-DS).
void TestAppModelHelpers::theCategoryDoesNotFollowTheLanguage()
{
    KLocalizedString::setLanguages({QStringLiteral("de")});
    if (bucketLabel(QStringLiteral("Utilities")) == QLatin1String("Utilities")) {
        KLocalizedString::clearLanguages();
        QSKIP("no German catalog installed for dev.xarbit.appgrid");
    }
    const QStringList result = AppModel::mapCategories({QStringLiteral("Utility"), QStringLiteral("Graphics")});
    QCOMPARE(result.first(), bucketLabel(QStringLiteral("Graphics")));
    KLocalizedString::clearLanguages();
}

void TestAppModelHelpers::mapsKnownCategoryToBuiltinBucket()
{
    const QStringList result = AppModel::mapCategories({QStringLiteral("Development")});
    QVERIFY(!result.isEmpty());
    QVERIFY(result.contains(QStringLiteral("Development")));
}

void TestAppModelHelpers::mapsMultipleCategoriesToBucket()
{
    const QStringList result = AppModel::mapCategories({QStringLiteral("AudioVideo"), QStringLiteral("Graphics")});
    QVERIFY(result.contains(QStringLiteral("Multimedia")));
    QVERIFY(result.contains(QStringLiteral("Graphics")));
}

void TestAppModelHelpers::unknownCategoriesFallToOther()
{
    const QStringList result = AppModel::mapCategories({QStringLiteral("NotARealCategory")});
    QCOMPARE(result, QStringList{QStringLiteral("Other")});
}

void TestAppModelHelpers::emptyInputReturnsOther()
{
    QCOMPARE(AppModel::mapCategories({}), QStringList{QStringLiteral("Other")});
}

// The first bucket is the app's category role (the chip in search results,
// the By Category sort key): it must not depend on QSet's per-process hash
// order, or it changes between runs.
void TestAppModelHelpers::mapCategoriesIsSorted()
{
    const QStringList result = AppModel::mapCategories({QStringLiteral("Qt"),
                                                        QStringLiteral("KDE"),
                                                        QStringLiteral("Development"),
                                                        QStringLiteral("TextEditor"),
                                                        QStringLiteral("Graphics"),
                                                        QStringLiteral("Game"),
                                                        QStringLiteral("Network")});
    QVERIFY(result.size() >= 3);
    QStringList sorted = result;
    sorted.sort();
    QCOMPARE(result, sorted);
}

// A category's key does not follow the language: the bucket token in simple
// mode, the top-level menu folder in KDE's menu (review 2026-12-13, Z1-DS).
void TestAppModelHelpers::categoryKeysAreStable()
{
    const QHash<QString, QString> simple = AppModel::categoryKeys(false, {});
    QVERIFY(simple.size() > 5);
    for (auto it = simple.cbegin(); it != simple.cend(); ++it) {
        QVERIFY(!it.value().isEmpty());
    }
    QCOMPARE(simple.key(QStringLiteral("Games")).isEmpty(), false);

    const QList<MenuTree::RawFolder> folders{{QStringLiteral("Games/"), QStringLiteral("Spiele"), QString()},
                                             {QStringLiteral("Games/Arcade/"), QStringLiteral("Arcade"), QString()}};
    const QHash<QString, QString> system = AppModel::categoryKeys(true, folders);
    QCOMPARE(system.value(QStringLiteral("Spiele")), QStringLiteral("Games"));
    QVERIFY(!system.contains(QStringLiteral("Arcade"))); // not top level
    // The menu-root apps' category, translated, keyed like the bucket (A10-DS).
    QCOMPARE(system.value(bucketLabel(QStringLiteral("Other"))), QStringLiteral("Other"));
    // A real folder with that caption keeps its own key (review 2026-12-14,
    // A12-DS).
    const QList<MenuTree::RawFolder> withOther{{QStringLiteral("Misc/"), bucketLabel(QStringLiteral("Other")), QString()}};
    QCOMPARE(AppModel::categoryKeys(true, withOther).value(bucketLabel(QStringLiteral("Other"))), QStringLiteral("Misc"));
}

QTEST_MAIN(TestAppModelHelpers)
#include "test_appmodel_helpers.moc"
