/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    AppGridConfigBase: the custom header actions as KConfig groups - saved
    and read back in order, a removed one gone from the file, announced when
    a read changes them, and the pre-release JSON form turned into groups.
*/

#include "state/appgridconfigbase.h"
#include "state/configsync.h"

#include <KConfig>
#include <KConfigGroup>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

namespace
{
QVariantMap action(const char *id, const QString &command, const char *placement = "bar")
{
    return {
        {QStringLiteral("id"), QString::fromLatin1(id)},
        {QStringLiteral("label"), QStringLiteral("Label, with comma")},
        {QStringLiteral("icon"), QStringLiteral("view-refresh")},
        {QStringLiteral("command"), command},
        {QStringLiteral("runInTerminal"), true},
        {QStringLiteral("placement"), QString::fromLatin1(placement)},
    };
}
}

class TestAppGridConfigBase : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void savedAsGroupsAndReadBack()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("appgridrc"));
        // A command with the characters a list or JSON would have to escape.
        const QVariantList actions{action("custom-2", QStringLiteral("sh -c \"echo a,b\"")), action("custom-1", QStringLiteral("ls"), "menu")};
        {
            AppGridConfigBase config(path);
            QSignalSpy changed(&config, &AppGridConfigBase::customHeaderActionsChanged);
            config.setCustomHeaderActions(actions);
            QCOMPARE(changed.count(), 1);
            QVERIFY(config.isSaveNeeded());
            QVERIFY(config.save());
        }
        const KConfig file(path, KConfig::SimpleConfig);
        QCOMPARE(file.group(QStringLiteral("General")).readEntry("customHeaderActions", QStringList()),
                 (QStringList{QStringLiteral("custom-2"), QStringLiteral("custom-1")}));
        const KConfigGroup two = file.group(QStringLiteral("CustomHeaderActions")).group(QStringLiteral("custom-2"));
        QCOMPARE(two.readEntry("Command", QString()), QStringLiteral("sh -c \"echo a,b\""));
        QCOMPARE(two.readEntry("RunInTerminal", false), true);

        AppGridConfigBase reopened(path);
        QCOMPARE(reopened.customHeaderActions(), actions);
        QVERIFY(!reopened.isSaveNeeded());

        // One removed: its group goes too.
        reopened.setCustomHeaderActions({actions.at(1)});
        QVERIFY(reopened.save());
        const KConfig after(path, KConfig::SimpleConfig);
        QVERIFY(!after.group(QStringLiteral("CustomHeaderActions")).hasGroup(QStringLiteral("custom-2")));
        QCOMPARE(after.group(QStringLiteral("General")).readEntry("customHeaderActions", QStringList()), QStringList{QStringLiteral("custom-1")});
    }

    void aReadThatChangesThemIsAnnounced()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("appgridrc"));
        AppGridConfigBase reader(path);
        QSignalSpy changed(&reader, &AppGridConfigBase::customHeaderActionsChanged);
        {
            AppGridConfigBase writer(path);
            writer.setCustomHeaderActions({action("custom-1", QStringLiteral("ls"))});
            QVERIFY(writer.save());
        }
        reader.config()->reparseConfiguration();
        reader.read();
        QCOMPARE(changed.count(), 1);
        QCOMPARE(reader.customHeaderActions().size(), 1);
        reader.read(); // nothing new
        QCOMPARE(changed.count(), 1);
    }

    void preReleaseJsonBecomesGroups()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("appgridrc"));
        {
            KConfig file(path, KConfig::SimpleConfig);
            file.group(QStringLiteral("General"))
                .writeEntry(
                    "customHeaderActions",
                    QStringList{QStringLiteral("{\"command\":\"plasmashell --replace\",\"icon\":\"view-refresh\",\"id\":\"custom-1\",\"label\":\"Restart, "
                                               "Plasma\",\"placement\":\"menu\",\"runInTerminal\":false}")});
            QVERIFY(ConfigSync::now(file));
        }
        AppGridConfigBase config(path);
        QCOMPARE(config.customHeaderActions().size(), 1);
        const QVariantMap a = config.customHeaderActions().first().toMap();
        QCOMPARE(a.value(QStringLiteral("label")).toString(), QStringLiteral("Restart, Plasma"));
        QCOMPARE(a.value(QStringLiteral("command")).toString(), QStringLiteral("plasmashell --replace"));
        QCOMPARE(a.value(QStringLiteral("placement")).toString(), QStringLiteral("menu"));
        const KConfig file(path, KConfig::SimpleConfig);
        QCOMPARE(file.group(QStringLiteral("General")).readEntry("customHeaderActions", QStringList()), QStringList{QStringLiteral("custom-1")});
        QCOMPARE(file.group(QStringLiteral("CustomHeaderActions")).group(QStringLiteral("custom-1")).readEntry("Label", QString()),
                 QStringLiteral("Restart, Plasma"));
    }
};

QTEST_GUILESS_MAIN(TestAppGridConfigBase)
#include "test_appgridconfigbase.moc"
