/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Key parity for the settings pages. The *Content.qml pages are hosted by the
    daemon's settings window, which buffers every main.xml entry: each key a
    page touches, directly or through the config helpers it embeds, must be an
    entry in main.xml. The one Plasma applet page, ConfigButton.qml, is its own
    wrapper: Plasma only loads and saves keys it exposes as `cfg_<key>`, so
    every key it uses must be a property of its buffer and every key it writes
    a `cfg_` alias. The launcher's read surface, ConfigCache, must cover every
    main.xml entry too.
*/

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QSet>
#include <QTest>

namespace
{
const QString kConfigDir = QStringLiteral(APPGRID_SOURCE_DIR "/package/contents/ui/config");
const QString kSchema = QStringLiteral(APPGRID_SOURCE_DIR "/package/contents/config/main.xml");
// The settings main.xml cannot describe, items of their own on the same config.
const QString kConfigBase = QStringLiteral(APPGRID_SOURCE_DIR "/src/appgridconfigbase.h");

QString readFile(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }
    return QString::fromUtf8(file.readAll());
}

QSet<QString> matches(const QString &text, const QRegularExpression &re)
{
    QSet<QString> result;
    auto it = re.globalMatch(text);
    while (it.hasNext()) {
        result.insert(it.next().captured(1));
    }
    return result;
}

// Keys a page uses through `configuration.<key>` (any access, or only writes
// when @p writesOnly), including the config-dir helper components it
// instantiates (IconPickerButton, ...).
QSet<QString> keysUsedBy(const QString &pageFile, bool writesOnly)
{
    static const QRegularExpression anyRe(QStringLiteral("\\bconfiguration\\.([A-Za-z]+)"));
    static const QRegularExpression writeRe(QStringLiteral("\\bconfiguration\\.([A-Za-z]+)\\s*=(?!=)"));
    const QRegularExpression &keyRe = writesOnly ? writeRe : anyRe;
    const QString page = readFile(pageFile);
    QSet<QString> keys = matches(page, keyRe);

    const QStringList helpers = QDir(kConfigDir).entryList({QStringLiteral("*.qml")}, QDir::Files);
    for (const QString &helper : helpers) {
        const QString type = QFileInfo(helper).completeBaseName();
        if (type == QFileInfo(pageFile).completeBaseName()) {
            continue;
        }
        const QRegularExpression instanceRe(QStringLiteral("\\b%1\\s*\\{").arg(type));
        if (instanceRe.match(page).hasMatch()) {
            keys.unite(matches(readFile(kConfigDir + QLatin1Char('/') + helper), keyRe));
        }
    }
    return keys;
}
}

class TestConfigKeys : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void wrapperExposesEveryKey_data()
    {
        QTest::addColumn<QString>("page");
        QTest::addColumn<QString>("wrapper");
        // The button page is its own wrapper and embeds the shared helpers.
        QTest::newRow("ConfigButton.qml") << QStringLiteral("ConfigButton.qml") << QStringLiteral("ConfigButton.qml");
    }

    void wrapperExposesEveryKey()
    {
        QFETCH(QString, page);
        QFETCH(QString, wrapper);

        const QString wrapperText = readFile(kConfigDir + QLatin1Char('/') + wrapper);
        QVERIFY2(!wrapperText.isEmpty(), qPrintable(QStringLiteral("missing wrapper ") + wrapper));
        static const QRegularExpression cfgRe(QStringLiteral("\\bproperty\\s+alias\\s+cfg_([A-Za-z]+)"));
        static const QRegularExpression propRe(QStringLiteral("\\bproperty\\s+[\\w<>]+\\s+([A-Za-z]+)\\b"));
        const QSet<QString> saved = matches(wrapperText, cfgRe);
        const QSet<QString> provided = matches(wrapperText, propRe);
        const QString schema = readFile(kSchema);
        const QString pagePath = kConfigDir + QLatin1Char('/') + page;

        for (const QString &key : keysUsedBy(pagePath, false)) {
            QVERIFY2(provided.contains(key), qPrintable(QStringLiteral("%1 uses configuration.%2 but %3 provides no such property").arg(page, key, wrapper)));
            QVERIFY2(schema.contains(QStringLiteral("<entry name=\"%1\"").arg(key)),
                     qPrintable(QStringLiteral("%1 uses %2, missing in main.xml").arg(page, key)));
        }
        for (const QString &key : keysUsedBy(pagePath, true)) {
            QVERIFY2(saved.contains(key),
                     qPrintable(QStringLiteral("%1 writes configuration.%2 but %3 has no cfg_%2, so it is never saved").arg(page, key, wrapper)));
        }
    }

    void contentPageKeysAreInTheSchema()
    {
        const QStringList contents = QDir(kConfigDir).entryList({QStringLiteral("Config*Content.qml")}, QDir::Files);
        QVERIFY(!contents.isEmpty());
        const QString schema = readFile(kSchema);
        const QString base = readFile(kConfigBase);
        for (const QString &content : contents) {
            for (const QString &key : keysUsedBy(kConfigDir + QLatin1Char('/') + content, false)) {
                QVERIFY2(schema.contains(QStringLiteral("<entry name=\"%1\"").arg(key))
                             || base.contains(QStringLiteral("Q_PROPERTY(QVariantList %1 ").arg(key)),
                         qPrintable(QStringLiteral("%1 uses %2, in neither main.xml nor AppGridConfigBase").arg(content, key)));
            }
        }
    }

    // The launcher reads every setting through ConfigCache's typed
    // properties; a schema entry it lacks would read as undefined there.
    void configCacheReadsEverySetting()
    {
        static const QRegularExpression entryRe(QStringLiteral("<entry name=\"([A-Za-z]+)\""));
        static const QRegularExpression cacheRe(QStringLiteral("\\bproperty\\s+[\\w<>]+\\s+([A-Za-z]+)\\s*:\\s*source\\.\\1\\b"));
        const QString cache = readFile(QStringLiteral(APPGRID_SOURCE_DIR "/package/contents/ui/controllers/ConfigCache.qml"));
        QVERIFY(!cache.isEmpty());
        const QSet<QString> read = matches(cache, cacheRe);
        const QSet<QString> entries = matches(readFile(kSchema), entryRe);
        QVERIFY(!entries.isEmpty());
        for (const QString &key : entries) {
            QVERIFY2(read.contains(key), qPrintable(QStringLiteral("ConfigCache.qml has no property for main.xml entry %1").arg(key)));
        }
    }
};

QTEST_GUILESS_MAIN(TestConfigKeys)
#include "test_configkeys.moc"
