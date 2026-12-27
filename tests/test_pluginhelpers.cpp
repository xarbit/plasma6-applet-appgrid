/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Coverage for the pure helpers extracted from AppGridPlugin: /etc/shells
    and /etc/os-release parsing, tilde expansion, and the file-browser
    directory listing (exercised against a QTemporaryDir).
*/

#include <KConfigGroup>
#include <KSharedConfig>

#include <QDir>
#include <QFile>
#include <QList>
#include <QProcess>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>
#include <QUrl>
#include <QVariantMap>

#include "pluginhelpers.h"

using namespace PluginHelpers;

class TestPluginHelpers : public QObject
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
    // The desktop file ID: below applications/, "/" as "-"; the basename
    // outside an applications/ dir (port of main 337aaec).
    void desktopFileIdFollowsTheSpec()
    {
        // The applications directories these paths stand in, read when asked.
        qputenv("XDG_DATA_HOME", "/home/u/.local/share");
        qputenv("XDG_DATA_DIRS", "/usr/share");
        QCOMPARE(PluginHelpers::desktopFileId(QStringLiteral("/usr/share/applications/org.kde.kate.desktop")), QStringLiteral("org.kde.kate.desktop"));
        QCOMPARE(PluginHelpers::desktopFileId(QStringLiteral("/usr/share/applications/kde/foo.desktop")), QStringLiteral("kde-foo.desktop"));
        QCOMPARE(PluginHelpers::desktopFileId(QStringLiteral("/home/u/.local/share/applications/wine/Notepad.desktop")),
                 QStringLiteral("wine-Notepad.desktop"));
        // A file outside them is no app: not by its basename, not in a folder
        // merely named applications (port of main 2dc87249, B2-DS).
        QCOMPARE(PluginHelpers::desktopFileId(QStringLiteral("/opt/foo/bar.desktop")), QString());
        QCOMPARE(PluginHelpers::desktopFileId(QStringLiteral("/home/u/src/x/applications/foo.desktop")), QString());
    }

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

    void parseOsPrettyName_unquotes()
    {
        const QString contents = QStringLiteral("NAME=Arch\nPRETTY_NAME=\"Arch Linux\"\nID=arch\n");
        QCOMPARE(parseOsPrettyName(contents), QStringLiteral("Arch Linux"));
    }

    void parseOsPrettyName_unquotedValue()
    {
        QCOMPARE(parseOsPrettyName(QStringLiteral("PRETTY_NAME=Fedora\n")), QStringLiteral("Fedora"));
    }

    void parseOsPrettyName_missing()
    {
        QCOMPARE(parseOsPrettyName(QStringLiteral("NAME=Foo\nID=foo\n")), QString());
    }

    // CRLF endings (e.g. an os-release file written or copied via Windows
    // tooling) used to leak a trailing \r into the value because the
    // closing quote-strip didn't see endsWith('"').
    void parseOsPrettyName_handlesCrlf()
    {
        QCOMPARE(parseOsPrettyName(QStringLiteral("PRETTY_NAME=\"Foo\"\r\n")), QStringLiteral("Foo"));
        QCOMPARE(parseOsPrettyName(QStringLiteral("PRETTY_NAME=Bar\r\n")), QStringLiteral("Bar"));
    }

    // Comment lines must not be matched as the key.
    void parseOsPrettyName_skipsCommentLines()
    {
        const QString contents = QStringLiteral(
            "# generated header\n"
            "NAME=Foo\n"
            "# PRETTY_NAME=\"NOT THIS\"\n"
            "PRETTY_NAME=\"Real\"\n");
        QCOMPARE(parseOsPrettyName(contents), QStringLiteral("Real"));
    }

    // An indented line is tolerated thanks to the per-line trim;
    // documents that current behavior rather than relying on it.
    void parseOsPrettyName_toleratesLeadingWhitespace()
    {
        QCOMPARE(parseOsPrettyName(QStringLiteral("    PRETTY_NAME=Indented\n")), QStringLiteral("Indented"));
    }

    // The first matching key wins; later definitions are ignored
    // (matches how shell `source` evaluation would treat the file).
    void parseOsPrettyName_returnsFirstMatch()
    {
        const QString contents = QStringLiteral(
            "PRETTY_NAME=First\n"
            "PRETTY_NAME=Second\n");
        QCOMPARE(parseOsPrettyName(contents), QStringLiteral("First"));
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

    // The terminal wrapper runs the user's command, then the prompt, for
    // commands that end in "&" or ";" or carry a comment too.
    void terminalCommandLine_runsCommandThenPrompt_data()
    {
        QTest::addColumn<QString>("command");
        QTest::addColumn<QString>("expected");
        QTest::newRow("plain") << QStringLiteral("echo hi") << QStringLiteral("hi");
        QTest::newRow("trailing &") << QStringLiteral("echo hi; true &") << QStringLiteral("hi");
        QTest::newRow("trailing ;") << QStringLiteral("echo hi;") << QStringLiteral("hi");
        QTest::newRow("comment") << QStringLiteral("echo hi # note") << QStringLiteral("hi");
        QTest::newRow("quote") << QStringLiteral("echo 'it''s'") << QStringLiteral("its");
        // A syntax error or an exit in the command ended the wrapper too: the
        // terminal closed before the prompt, its message gone (review
        // 2026-12-15, Z2-SO).
        QTest::newRow("exit") << QStringLiteral("echo hi; exit 3") << QStringLiteral("hi");
        QTest::newRow("unterminated quote") << QStringLiteral("echo \"hi") << QString();
    }

    void terminalCommandLine_runsCommandThenPrompt()
    {
        QFETCH(QString, command);
        QFETCH(QString, expected);
        // The terminal gets the line as one string and hands it to a shell.
        QProcess sh;
        sh.start(QStringLiteral("/bin/sh"), {QStringLiteral("-c"), terminalCommandLine(QStringLiteral("/bin/sh"), command)});
        sh.closeWriteChannel(); // `read _` returns at once
        QVERIFY(sh.waitForFinished(5000));
        const QString out = QString::fromUtf8(sh.readAllStandardOutput());
        QVERIFY2(out.contains(expected), qPrintable(out));
        QVERIFY2(out.contains(QStringLiteral("[Press Enter to close]")), qPrintable(out + QString::fromUtf8(sh.readAllStandardError())));
    }

    void mimeAppsDefaults_extractsDefaultSection()
    {
        const QString contents = QStringLiteral(
            "[Added Associations]\n"
            "text/plain=ignored.desktop;\n"
            "[Default Applications]\n"
            "text/html=firefox.desktop;chromium.desktop\n"
            "# comment line\n"
            "application/pdf=okular.desktop\n"
            "[Removed Associations]\n"
            "text/html=alsoignored.desktop\n");
        QStringList ids = mimeAppsDefaults({contents});
        ids.sort();
        // The default is the first entry of a type's list.
        QCOMPARE(ids, QStringList({QStringLiteral("firefox.desktop"), QStringLiteral("okular.desktop")}));
    }

    // First match per MIME type: the user's choice in a more important file
    // hides the system's default for that type.
    void mimeAppsDefaults_firstFileWinsPerType()
    {
        QStringList ids = mimeAppsDefaults({QStringLiteral("[Default Applications]\nx-scheme-handler/http=firefox.desktop\n"),
                                            QStringLiteral("[Default Applications]\n"
                                                           "x-scheme-handler/http=chromium.desktop\n"
                                                           "text/plain=org.kde.kate.desktop\n")});
        ids.sort();
        QCOMPARE(ids, QStringList({QStringLiteral("firefox.desktop"), QStringLiteral("org.kde.kate.desktop")}));
    }

    // A type's default is the first entry that is installed; with none, a
    // later file is asked (review 2026-12-15, A5-SO).
    void mimeAppsDefaults_skipsWhatIsNotInstalled()
    {
        const auto installed = [](const QString &id) {
            return id != QLatin1String("gone.desktop");
        };
        QStringList ids = mimeAppsDefaults({QStringLiteral("[Default Applications]\n"
                                                           "text/html=gone.desktop;firefox.desktop\n"
                                                           "text/plain=gone.desktop\n"),
                                            QStringLiteral("[Default Applications]\ntext/plain=org.kde.kate.desktop\n")},
                                           installed);
        ids.sort();
        QCOMPARE(ids, QStringList({QStringLiteral("firefox.desktop"), QStringLiteral("org.kde.kate.desktop")}));
    }

    void mimeAppsDefaults_emptyOnNoDefaultSection()
    {
        QVERIFY(mimeAppsDefaults({QString()}).isEmpty());
        QVERIFY(mimeAppsDefaults({QStringLiteral("[Added Associations]\ntext/plain=foo.desktop\n")}).isEmpty());
    }

    void desktopPathFromRunnerUrls_findsFirstDesktop()
    {
        const QList<QUrl> urls{QUrl::fromLocalFile(QStringLiteral("/tmp/note.txt")),
                               QUrl::fromLocalFile(QStringLiteral("/usr/share/applications/org.kde.kate.desktop"))};
        QCOMPARE(desktopPathFromRunnerUrls(QVariant::fromValue(urls)), QStringLiteral("/usr/share/applications/org.kde.kate.desktop"));
    }

    void desktopPathFromRunnerUrls_emptyWhenNoDesktop()
    {
        const QList<QUrl> urls{QUrl::fromLocalFile(QStringLiteral("/tmp/note.txt"))};
        QVERIFY(desktopPathFromRunnerUrls(QVariant::fromValue(urls)).isEmpty());
        QVERIFY(desktopPathFromRunnerUrls(QVariant()).isEmpty());
    }

    void parseKdeTerminalDefaults_readsTerminalKeysOnly()
    {
        // TerminalApplication (exec line) + TerminalService (.desktop id, current
        // Plasma 6) are both read. Browser keys are NOT — the browser default
        // comes from KApplicationTrader, so a stale kdeglobals copy can't shadow
        // it. Keys outside [General] are ignored.
        const QString contents = QStringLiteral(
            "[General]\n"
            "TerminalApplication=/usr/bin/ghostty --gtk-single-instance=true\n"
            "TerminalService=org.kde.konsole.desktop\n"
            "BrowserApplication=firefox.desktop\n"
            "BrowserService=vivaldi-stable.desktop\n"
            "[KDE]\n"
            "TerminalApplication=should-be-ignored\n");
        const QStringList v = parseKdeTerminalDefaults(contents);
        QVERIFY(v.contains(QStringLiteral("/usr/bin/ghostty --gtk-single-instance=true")));
        QVERIFY(v.contains(QStringLiteral("org.kde.konsole.desktop")));
        QVERIFY(!v.contains(QStringLiteral("firefox.desktop")));
        QVERIFY(!v.contains(QStringLiteral("vivaldi-stable.desktop")));
        QVERIFY(!v.contains(QStringLiteral("should-be-ignored")));
    }

    void parseKdeTerminalDefaults_emptyOutsideGeneral()
    {
        QVERIFY(parseKdeTerminalDefaults(QString()).isEmpty());
        QVERIFY(parseKdeTerminalDefaults(QStringLiteral("[KDE]\nTerminalApplication=x\n")).isEmpty());
    }

    void execBinaryName_stripsPathAndArgs()
    {
        QCOMPARE(execBinaryName(QStringLiteral("/usr/bin/ghostty --gtk-single-instance=true")), QStringLiteral("ghostty"));
        QCOMPARE(execBinaryName(QStringLiteral("konsole")), QStringLiteral("konsole"));
        QCOMPARE(execBinaryName(QStringLiteral("firefox.desktop")), QStringLiteral("firefox.desktop"));
        QCOMPARE(execBinaryName(QStringLiteral("  /opt/x/bin/foo -e ")), QStringLiteral("foo"));
        QCOMPARE(execBinaryName(QStringLiteral("\"/usr/bin/ghostty\"")), QStringLiteral("ghostty"));
        // A quoted path with a space is one argument (port of main 40bc5f3).
        QCOMPARE(execBinaryName(QStringLiteral("\"/opt/My Terminal/term\" -e")), QStringLiteral("term"));
        QCOMPARE(execBinaryName(QStringLiteral("'/opt/My Terminal/term'")), QStringLiteral("term"));
        QVERIFY(execBinaryName(QString()).isEmpty());
    }

    void readRunnerFavorites_readsOrderedPluginList()
    {
        QTemporaryDir dir;
        auto cfg = KSharedConfig::openConfig(dir.filePath(QStringLiteral("krunnerrc")), KConfig::SimpleConfig);
        const QStringList arrangement{QStringLiteral("windows"), QStringLiteral("krunner_services"), QStringLiteral("krunner_systemsettings")};
        cfg->group(QStringLiteral("Plugins")).group(QStringLiteral("Favorites")).writeEntry("plugins", arrangement);

        // Order must be preserved exactly — it is the plugin arrangement.
        QCOMPARE(readRunnerFavorites(cfg), arrangement);
    }

    void readRunnerFavorites_emptyWhenUnsetOrNull()
    {
        QTemporaryDir dir;
        auto cfg = KSharedConfig::openConfig(dir.filePath(QStringLiteral("empty")), KConfig::SimpleConfig);
        QVERIFY(readRunnerFavorites(cfg).isEmpty()); // group/key absent
        QVERIFY(readRunnerFavorites(KSharedConfig::Ptr()).isEmpty()); // null config
    }

    // Defaults come from every mimeapps.list the XDG spec names, including
    // the desktop-specific kde-mimeapps.list: plasma-desktop ships its
    // defaults as /usr/share/applications/kde-mimeapps.list, and a user's
    // own may sit in ~/.local/share/applications or $XDG_CONFIG_DIRS.
    void loadMimeAppsDefaults_readsEveryXdgList()
    {
        QStandardPaths::setTestModeEnabled(true);
        const QString data = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + QStringLiteral("/applications");
        const QString config = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation);
        QVERIFY(QDir().mkpath(data));
        QVERIFY(QDir().mkpath(config));
        const auto write = [](const QString &path, const QByteArray &id) {
            QFile f(path);
            QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
            f.write("[Default Applications]\nx-appgrid/test-" + id + "=appgrid-" + id + ".desktop\n");
        };
        write(data + QStringLiteral("/kde-mimeapps.list"), "datakde");
        write(data + QStringLiteral("/mimeapps.list"), "data");
        write(config + QStringLiteral("/kde-mimeapps.list"), "configkde");
        const QStringList ids = PluginHelpers::loadMimeAppsDefaults({}); // every entry counts
        QFile::remove(data + QStringLiteral("/kde-mimeapps.list"));
        QFile::remove(data + QStringLiteral("/mimeapps.list"));
        QFile::remove(config + QStringLiteral("/kde-mimeapps.list"));
        QStandardPaths::setTestModeEnabled(false);
        QVERIFY2(ids.contains(QStringLiteral("appgrid-datakde.desktop")), qPrintable(ids.join(u',')));
        QVERIFY(ids.contains(QStringLiteral("appgrid-data.desktop")));
        QVERIFY(ids.contains(QStringLiteral("appgrid-configkde.desktop")));
    }
};

QTEST_GUILESS_MAIN(TestPluginHelpers)
#include "test_pluginhelpers.moc"
