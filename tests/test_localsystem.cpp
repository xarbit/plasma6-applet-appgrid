/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    LocalSystem: which shells there are, and how a command is run in one.
*/

#include <QProcess>
#include <QTest>

#include "system/localsystem.h"

using namespace LocalSystem;

class TestLocalSystem : public QObject
{
    Q_OBJECT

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
