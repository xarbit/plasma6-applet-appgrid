/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    ConfigCleanup: only the keys no current code reads are dropped.
*/

#include <KConfig>
#include <KConfigGroup>
#include <KSharedConfig>

#include <QFile>
#include <QTemporaryDir>
#include <QTest>

#include "configcleanup.h"

using namespace ConfigCleanup;

class TestConfigCleanup : public QObject
{
    Q_OBJECT

private:
    // Write @p contents to a file in @p dir and return its path.
    static QString writeFile(const QTemporaryDir &dir, const QString &contents)
    {
        const QString path = dir.filePath(QStringLiteral("config"));
        QFile file(path);
        if (file.open(QIODevice::WriteOnly)) {
            file.write(contents.toUtf8());
        }
        return path;
    }

private Q_SLOTS:
    void pruneObsoleteKeys_dropsDeadFieldsOnly()
    {
        QTemporaryDir dir;
        auto cfg = KSharedConfig::openConfig(dir.filePath(QStringLiteral("appgridrc")), KConfig::SimpleConfig);
        KConfigGroup g = cfg->group(QStringLiteral("General"));
        g.writeEntry(QStringLiteral("favoritesPortedToKAstats"), true); // dead migration flag
        g.writeEntry(QStringLiteral("enableBlur"), false); // dead appearance key
        g.writeEntry(QStringLiteral("gridColumns"), 6); // live schema key
        g.writeEntry(QStringLiteral("hiddenApps"), QStringList{QStringLiteral("a.desktop")}); // launch-state key

        pruneObsoleteKeys(g);

        QVERIFY(!g.hasKey(QStringLiteral("favoritesPortedToKAstats")));
        QVERIFY(!g.hasKey(QStringLiteral("enableBlur")));
        QVERIFY(g.hasKey(QStringLiteral("gridColumns")));
        QVERIFY(g.hasKey(QStringLiteral("hiddenApps")));
    }

    // "Open on the screen with mouse focus" became the screen to open on
    // (#236): off was the panel's screen; on, the active one, is the default
    // and needs no entry; a value already set wins.
    void pruneObsoleteKeys_carriesTheOpenScreenOver()
    {
        const QString oldKey = QStringLiteral("openOnActiveScreen");
        const QString newKey = QStringLiteral("openOnScreen");
        QTemporaryDir dir;
        auto cfg = KSharedConfig::openConfig(dir.filePath(QStringLiteral("appgridrc")), KConfig::SimpleConfig);
        KConfigGroup g = cfg->group(QStringLiteral("General"));

        g.writeEntry(oldKey, false);
        pruneObsoleteKeys(g);
        QVERIFY(!g.hasKey(oldKey));
        QCOMPARE(g.readEntry(newKey, -1), 1);

        g.deleteEntry(newKey);
        g.writeEntry(oldKey, true);
        pruneObsoleteKeys(g);
        QVERIFY(!g.hasKey(oldKey));
        QVERIFY(!g.hasKey(newKey));

        g.writeEntry(newKey, 2);
        g.writeEntry(oldKey, false);
        pruneObsoleteKeys(g);
        QCOMPARE(g.readEntry(newKey, -1), 2);
    }

    // "Start with favorites tab" became the start tab (#222): on was the
    // favourites (1); off, All, is the default and needs no entry; a value
    // already set wins.
    void pruneObsoleteKeys_carriesTheStartTabOver()
    {
        const QString oldKey = QStringLiteral("startWithFavorites");
        const QString newKey = QStringLiteral("startTab");
        QTemporaryDir dir;
        auto cfg = KSharedConfig::openConfig(dir.filePath(QStringLiteral("appgridrc")), KConfig::SimpleConfig);
        KConfigGroup g = cfg->group(QStringLiteral("General"));

        g.writeEntry(oldKey, true);
        pruneObsoleteKeys(g);
        QVERIFY(!g.hasKey(oldKey));
        QCOMPARE(g.readEntry(newKey, -1), 1);

        g.deleteEntry(newKey);
        g.writeEntry(oldKey, false);
        pruneObsoleteKeys(g);
        QVERIFY(!g.hasKey(oldKey));
        QVERIFY(!g.hasKey(newKey));

        g.writeEntry(newKey, 2);
        g.writeEntry(oldKey, true);
        pruneObsoleteKeys(g);
        QCOMPARE(g.readEntry(newKey, -1), 2);
    }
};

QTEST_GUILESS_MAIN(TestConfigCleanup)
#include "test_configcleanup.moc"
