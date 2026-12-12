/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    LocalSystem: /etc/shells parsing, tilde expansion and the file
    browser's directory listing (against a QTemporaryDir).
*/

#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QProcess>
#include <QTest>
#include <QVariantMap>

#include "localsystem.h"

using namespace LocalSystem;

class TestLocalSystem : public QObject
{
    Q_OBJECT

private:
    static QStringList entryNames(const QVariantList &list)
    {
        QStringList names;
        for (const auto &v : list) {
            names << v.toMap().value(QStringLiteral("name")).toString();
        }
        return names;
    }

private Q_SLOTS:
    void parseShells_keepsValidLines()
    {
        const QString contents = QStringLiteral(
            "# /etc/shells: valid login shells\n"
            "/bin/bash\n"
            "\n"
            "   /usr/bin/zsh   \n"
            "#/bin/disabled\n"
            "/bin/sh\n");
        const QStringList shells = parseShells(contents);
        QCOMPARE(shells, QStringList({QStringLiteral("/bin/bash"), QStringLiteral("/usr/bin/zsh"), QStringLiteral("/bin/sh")}));
    }

    void parseShells_emptyOnBlank()
    {
        QVERIFY(parseShells(QString()).isEmpty());
        QVERIFY(parseShells(QStringLiteral("# only a comment\n\n")).isEmpty());
    }

    void expandTilde_expandsLeading()
    {
        QCOMPARE(expandTilde(QStringLiteral("~/Documents")), QDir::homePath() + QStringLiteral("/Documents"));
        QCOMPARE(expandTilde(QStringLiteral("~")), QDir::homePath());
    }

    void expandTilde_leavesAbsoluteAndRelative()
    {
        QCOMPARE(expandTilde(QStringLiteral("/etc/hosts")), QStringLiteral("/etc/hosts"));
        QCOMPARE(expandTilde(QStringLiteral("relative/path")), QStringLiteral("relative/path"));
    }

    void listDirectoryAt_listsDirsFirst()
    {
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        QDir d(tmp.path());
        QVERIFY(d.mkdir(QStringLiteral("subdir")));
        QFile fa(d.filePath(QStringLiteral("first.txt")));
        QVERIFY(fa.open(QIODevice::WriteOnly));
        QFile fb(d.filePath(QStringLiteral("second.log")));
        QVERIFY(fb.open(QIODevice::WriteOnly));

        const QVariantList list = listDirectoryAt(tmp.path());
        const QStringList names = entryNames(list);
        QVERIFY(names.contains(QStringLiteral("subdir")));
        QVERIFY(names.contains(QStringLiteral("first.txt")));
        QVERIFY(names.contains(QStringLiteral("second.log")));

        // Every directory entry must precede every file entry (DirsFirst).
        int lastDir = -1;
        int firstFile = list.size();
        for (int i = 0; i < list.size(); ++i) {
            if (list.at(i).toMap().value(QStringLiteral("isDir")).toBool()) {
                lastDir = i;
            } else if (firstFile == list.size()) {
                firstFile = i;
            }
        }
        QVERIFY(lastDir < firstFile);
    }

    void listDirectoryAt_partialPathFilters()
    {
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        QDir d(tmp.path());
        QFile fa(d.filePath(QStringLiteral("first.txt")));
        QVERIFY(fa.open(QIODevice::WriteOnly));
        QFile fb(d.filePath(QStringLiteral("second.log")));
        QVERIFY(fb.open(QIODevice::WriteOnly));

        const QStringList names = entryNames(listDirectoryAt(tmp.path() + QStringLiteral("/fir")));
        QCOMPARE(names, QStringList({QStringLiteral("first.txt")}));
    }

    void listDirectoryAt_missingReturnsEmpty()
    {
        QVERIFY(listDirectoryAt(QStringLiteral("/nonexistent-appgrid-xyz/sub")).isEmpty());
    }

    // shapeListing: the part of a listing that does no I/O, shared by the
    // synchronous lister and the KIO listing the file browser uses.
    void shapeListing_hidesDotfilesAddsParentAndSorts()
    {
        const QList<ListingEntry> raw{
            {QStringLiteral("b.txt"), false},
            {QStringLiteral(".hidden"), false},
            {QStringLiteral("."), true},
            {QStringLiteral(".."), true},
            {QStringLiteral("Adir"), true},
            {QStringLiteral("a.txt"), false},
        };
        const QVariantList list = shapeListing(raw, QStringLiteral("/data/x"), QString());
        QCOMPARE(entryNames(list), QStringList({QStringLiteral(".."), QStringLiteral("Adir"), QStringLiteral("a.txt"), QStringLiteral("b.txt")}));
        QCOMPARE(list.at(0).toMap().value(QStringLiteral("path")).toString(), QStringLiteral("/data/x/.."));
        QCOMPARE(list.at(1).toMap().value(QStringLiteral("icon")).toString(), QStringLiteral("folder"));
        QCOMPARE(list.at(2).toMap().value(QStringLiteral("path")).toString(), QStringLiteral("/data/x/a.txt"));
    }

    void shapeListing_noParentAtRootAndFilters()
    {
        const QList<ListingEntry> raw{{QStringLiteral("usr"), true}, {QStringLiteral("tmp"), true}};
        QCOMPARE(entryNames(shapeListing(raw, QStringLiteral("/"), QString())), QStringList({QStringLiteral("tmp"), QStringLiteral("usr")}));
        QCOMPARE(entryNames(shapeListing(raw, QStringLiteral("/"), QStringLiteral("US"))), QStringList({QStringLiteral("usr")}));
        QCOMPARE(shapeListing(raw, QStringLiteral("/"), QString()).at(0).toMap().value(QStringLiteral("path")).toString(), QStringLiteral("/tmp"));
    }

    void shapeListing_capsAt200()
    {
        QList<ListingEntry> raw;
        for (int i = 0; i < 500; ++i) {
            raw.append({QStringLiteral("f%1").arg(i, 3, 10, QLatin1Char('0')), false});
        }
        QCOMPARE(shapeListing(raw, QStringLiteral("/d"), QString()).size(), 200 + 1); // + ".."
    }

    // The icon comes from the file name alone: no file is opened, so a slow
    // mount costs nothing here.
    void shapeListing_iconFromExtension()
    {
        const QVariantList list = shapeListing({{QStringLiteral("notes.txt"), false}}, QStringLiteral("/"), QString());
        QCOMPARE(list.at(0).toMap().value(QStringLiteral("icon")).toString(), QStringLiteral("text-plain"));
    }

    // The terminal script runs the user's command, then the prompt, for
    // commands that end in "&" or ";" or carry a comment too.
    void terminalScript_runsCommandThenPrompt_data()
    {
        QTest::addColumn<QString>("command");
        QTest::newRow("plain") << QStringLiteral("echo hi");
        QTest::newRow("trailing &") << QStringLiteral("echo hi; true &");
        QTest::newRow("trailing ;") << QStringLiteral("echo hi;");
        QTest::newRow("comment") << QStringLiteral("echo hi # note");
    }

    void terminalScript_runsCommandThenPrompt()
    {
        QFETCH(QString, command);
        QProcess sh;
        sh.start(QStringLiteral("/bin/sh"), {QStringLiteral("-c"), terminalScript(command), QStringLiteral("appgrid"), QStringLiteral("PROMPT")});
        sh.closeWriteChannel();
        QVERIFY(sh.waitForFinished(5000));
        const QString out = QString::fromUtf8(sh.readAllStandardOutput());
        QVERIFY2(out.contains(QStringLiteral("hi")) && out.contains(QStringLiteral("PROMPT")), qPrintable(out + QString::fromUtf8(sh.readAllStandardError())));
    }

    void listDirectoryAt_classifiesIcons()
    {
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        QDir d(tmp.path());
        QVERIFY(d.mkdir(QStringLiteral("folder1")));

        for (const auto &v : listDirectoryAt(tmp.path())) {
            const auto map = v.toMap();
            if (map.value(QStringLiteral("isDir")).toBool()) {
                QCOMPARE(map.value(QStringLiteral("icon")).toString(), QStringLiteral("folder"));
            }
        }
    }
};

QTEST_GUILESS_MAIN(TestLocalSystem)
#include "test_localsystem.moc"
