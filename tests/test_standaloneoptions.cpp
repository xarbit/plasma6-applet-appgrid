/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    The standalone daemon's start-up parts: the command line it understands,
    and saving its settings shortly after the launcher changes them.
*/

#include "configautosave.h"
#include "standaloneoptions.h"

#include <KConfigGroup>
#include <KCoreConfigSkeleton>
#include <KSharedConfig>

#include <QTemporaryDir>
#include <QTest>

namespace
{
// A settings schema like the generated AppGridConfig: one property whose
// setter changes the setting in memory and emits its NOTIFY signal.
class TestConfig : public KCoreConfigSkeleton
{
    Q_OBJECT
    Q_PROPERTY(int value READ value WRITE setValue NOTIFY valueChanged)

public:
    explicit TestConfig(const KSharedConfig::Ptr &config)
        : KCoreConfigSkeleton(config)
    {
        setCurrentGroup(QStringLiteral("General"));
        m_item = addItemInt(QStringLiteral("value"), m_value, 0);
    }

    int value() const
    {
        return m_value;
    }
    // As the generated KConfigXT setters: notify on a change only (D11-GLM).
    void setValue(int newValue)
    {
        if (m_value == newValue) {
            return;
        }
        m_item->setValue(newValue);
        Q_EMIT valueChanged();
    }

Q_SIGNALS:
    void valueChanged();

private:
    int m_value = 0;
    KCoreConfigSkeleton::ItemInt *m_item = nullptr;
};

// As the generated AppGridConfig over AppGridConfigBase: a setting declared
// in the base class (customHeaderActions there).
class DerivedConfig : public TestConfig
{
    Q_OBJECT
    Q_PROPERTY(int unused READ unused CONSTANT)

public:
    using TestConfig::TestConfig;
    int unused() const
    {
        return 0;
    }
};
}

class TestStandaloneOptions : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void parsesEveryFlag()
    {
        const StandaloneOptions options = StandaloneOptions::parse({QStringLiteral("appgrid"),
                                                                    QStringLiteral("--daemon"),
                                                                    QStringLiteral("--configure"),
                                                                    QStringLiteral("--compact"),
                                                                    QStringLiteral("--replace"),
                                                                    QStringLiteral("--plasmoid-id=42")});
        QVERIFY(options.daemon);
        QVERIFY(options.configure);
        QVERIFY(options.compact);
        QVERIFY(options.replace);
        QCOMPARE(options.plasmoidId, QStringLiteral("42"));
    }

    // What a second launch asks the running daemon to do. --daemon comes
    // from autostart or the D-Bus/systemd unit, never from the user: with a
    // daemon already running it must not open the launcher.
    void secondLaunchForwardsItsIntent_data()
    {
        QTest::addColumn<QStringList>("arguments");
        QTest::addColumn<int>("forward");
        QTest::newRow("plain") << QStringList{QStringLiteral("appgrid")} << int(StandaloneOptions::Forward::Toggle);
        QTest::newRow("compact") << QStringList{QStringLiteral("appgrid"), QStringLiteral("--compact")} << int(StandaloneOptions::Forward::ToggleCompact);
        QTest::newRow("daemon") << QStringList{QStringLiteral("appgrid"), QStringLiteral("--daemon")} << int(StandaloneOptions::Forward::Nothing);
        // The autostart entry: never a toggle of one that runs.
        QTest::newRow("at login") << QStringList{QStringLiteral("appgrid"), QStringLiteral("--at-login")} << int(StandaloneOptions::Forward::Nothing);
    }

    void secondLaunchForwardsItsIntent()
    {
        QFETCH(QStringList, arguments);
        QFETCH(int, forward);
        QCOMPARE(int(StandaloneOptions::parse(arguments).forwardToRunningInstance()), forward);
    }

    void plainLaunchAsksForNothing()
    {
        const StandaloneOptions options = StandaloneOptions::parse({QStringLiteral("appgrid")});
        QVERIFY(!options.daemon);
        QVERIFY(!options.configure);
        QVERIFY(!options.compact);
        QVERIFY(!options.replace);
        QVERIFY(options.plasmoidId.isEmpty());
    }

    void savesShortlyAfterAChange()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("testrc"));
        TestConfig config(KSharedConfig::openConfig(path, KConfig::SimpleConfig));
        ConfigAutosave::install(&config, 10);

        config.setValue(7);
        config.setValue(8);
        QTRY_COMPARE(KConfigGroup(KSharedConfig::openConfig(path, KConfig::SimpleConfig), QStringLiteral("General")).readEntry("value", 0), 8);
    }

    // A setting a base class declares is saved too: AppGridConfig's
    // customHeaderActions sits in AppGridConfigBase, and only the generated
    // class's own properties were followed (review 2026-12-15, D6-OP).
    void savesTheBaseClassSettingsToo()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("testrc"));
        DerivedConfig config(KSharedConfig::openConfig(path, KConfig::SimpleConfig));
        ConfigAutosave::install(&config, 10);

        config.setValue(5);
        QTRY_COMPARE(KConfigGroup(KSharedConfig::openConfig(path, KConfig::SimpleConfig), QStringLiteral("General")).readEntry("value", 0), 5);
    }
};

QTEST_GUILESS_MAIN(TestStandaloneOptions)

#include "test_standaloneoptions.moc"
