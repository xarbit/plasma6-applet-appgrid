/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    LocalSystem: /etc/shells parsing, tilde expansion and the file
    browser's directory listing (against a QTemporaryDir).
*/

#include <pwd.h>
#include <unistd.h>

#include <QDir>
#include <QFile>
#include <QProcess>
#include <QTemporaryDir>
#include <QTest>
#include <QVariantMap>

#include "system/localsystem.h"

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

    // A command runs only in a shell /etc/shells lists: anything else - a
    // path not listed, a commented-out line, nothing - is /bin/sh.
    void admittedShell_onlyAListedOne()
    {
        const QString shells = QStringLiteral("# /etc/shells\n/bin/sh\n/usr/bin/zsh\n# /usr/bin/fish\n");
        QCOMPARE(LocalSystem::admittedShell(QStringLiteral("/usr/bin/zsh"), shells), QStringLiteral("/usr/bin/zsh"));
        QCOMPARE(LocalSystem::admittedShell(QStringLiteral("/tmp/evil"), shells), QStringLiteral("/bin/sh"));
        QCOMPARE(LocalSystem::admittedShell(QStringLiteral("/usr/bin/fish"), shells), QStringLiteral("/bin/sh"));
        QCOMPARE(LocalSystem::admittedShell(QString(), shells), QStringLiteral("/bin/sh"));
        QCOMPARE(LocalSystem::admittedShell(QStringLiteral("/usr/bin/zsh"), QString()), QStringLiteral("/bin/sh"));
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
        // A user's own name: their home ($HOME, as for "~"). Another user:
        // that user's home - root's, unless this runs as root (CI's
        // container, where root's home is $HOME). A name that is no user
        // stays as typed (D9-GLM).
        const passwd *self = getpwuid(getuid());
        QVERIFY(self);
        QCOMPARE(expandTilde(QLatin1Char('~') + QString::fromLocal8Bit(self->pw_name) + QStringLiteral("/x")), QDir::homePath() + QStringLiteral("/x"));
        if (getuid() != 0) {
            const passwd *root = getpwnam("root");
            QVERIFY(root);
            QCOMPARE(expandTilde(QStringLiteral("~root/x")), QString::fromLocal8Bit(root->pw_dir) + QStringLiteral("/x"));
        }
        QCOMPARE(expandTilde(QStringLiteral("~no-such-user-appgrid/x")), QStringLiteral("~no-such-user-appgrid/x"));
    }

    void expandTilde_leavesAbsoluteAndRelative()
    {
        QCOMPARE(expandTilde(QStringLiteral("/etc/hosts")), QStringLiteral("/etc/hosts"));
        QCOMPARE(expandTilde(QStringLiteral("relative/path")), QStringLiteral("relative/path"));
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
        QCOMPARE(list.at(0).toMap().value(QStringLiteral("path")).toString(), QStringLiteral("/data"));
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
    // The typed command runs as a child shell with its own argument: a syntax
    // error or an exit in it ended the wrapper too, the terminal closed
    // before "Press Enter" and its message went with it (review 2026-12-15,
    // Z2-SO).
    void terminalArgs_runsCommandThenPrompt_data()
    {
        QTest::addColumn<QString>("command");
        QTest::addColumn<QString>("expected");
        QTest::newRow("plain") << QStringLiteral("echo hi") << QStringLiteral("hi");
        QTest::newRow("trailing &") << QStringLiteral("echo hi; true &") << QStringLiteral("hi");
        QTest::newRow("trailing ;") << QStringLiteral("echo hi;") << QStringLiteral("hi");
        QTest::newRow("comment") << QStringLiteral("echo hi # note") << QStringLiteral("hi");
        QTest::newRow("exit") << QStringLiteral("echo hi; exit 3") << QStringLiteral("hi");
        QTest::newRow("unterminated quote") << QStringLiteral("echo \"hi") << QString();
        QTest::newRow("trailing backslash") << QStringLiteral("echo hi \\") << QString();
    }

    void terminalArgs_runsCommandThenPrompt()
    {
        QFETCH(QString, command);
        QFETCH(QString, expected);
        const QStringList args = terminalArgs(QStringLiteral("/bin/sh"), command, QStringLiteral("PROMPT"));
        QCOMPARE(args.constFirst(), QStringLiteral("/bin/sh"));
        QProcess sh;
        sh.start(args.constFirst(), args.mid(1));
        sh.closeWriteChannel();
        QVERIFY(sh.waitForFinished(5000));
        const QString out = QString::fromUtf8(sh.readAllStandardOutput());
        QVERIFY2(out.contains(QStringLiteral("PROMPT")), qPrintable(out + QString::fromUtf8(sh.readAllStandardError())));
        if (!expected.isEmpty()) {
            QVERIFY2(out.contains(expected), qPrintable(out));
        }
    }
};

QTEST_GUILESS_MAIN(TestLocalSystem)
#include "test_localsystem.moc"
