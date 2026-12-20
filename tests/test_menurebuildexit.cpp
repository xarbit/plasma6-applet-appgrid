/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    The application ends while MenuStore's rebuild runs: the daemon or
    plasmashell quitting right after an edit. The rebuild must be waited
    for while the application goes down. Left to exit(), it read files
    with KConfig's state already gone and crashed - when KSycoca was first
    used on the rebuild's own thread, as here: nothing in this process
    touches KSycoca on the UI thread. Passes by ending cleanly.
*/

#include "menu/menuedits.h"
#include "menu/menustore.h"

#include <QDir>
#include <QSaveFile>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>

namespace
{
void writeFile(const QString &path, const QByteArray &content)
{
    QDir().mkpath(QFileInfo(path).path());
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(content) != content.size() || !file.commit()) {
        qFatal("cannot write the test data");
    }
}
}

class TestMenuRebuildExit : public QObject
{
    Q_OBJECT

private:
    QTemporaryDir m_system;

private Q_SLOTS:
    void theApplicationEndsDuringARebuild()
    {
        QStandardPaths::setTestModeEnabled(true);
        qputenv("XDG_DATA_DIRS", (m_system.path() + QStringLiteral("/data")).toUtf8());
        qputenv("XDG_CONFIG_DIRS", (m_system.path() + QStringLiteral("/config")).toUtf8());
        qputenv("XDG_MENU_PREFIX", "appgrid-menurebuildexit-");
        // A fresh database each run: the rebuild is a full one, and long.
        qputenv("KDESYCOCA", QDir(m_system.path()).filePath(QStringLiteral("ksycoca")).toUtf8());
        writeFile(m_system.path() + QStringLiteral("/config/menus/appgrid-menurebuildexit-applications.menu"),
                  "<Menu><Name>Applications</Name><DefaultAppDirs/><DefaultDirectoryDirs/>"
                  "<Menu><Name>Utilities</Name><Include><Category>Utility</Category></Include></Menu>"
                  "<MergeFile>applications-kmenuedit.menu</MergeFile></Menu>\n");
        for (int i = 0; i < 3000; ++i) {
            writeFile(m_system.path() + QStringLiteral("/data/applications/exit-%1.desktop").arg(i),
                      "[Desktop Entry]\nType=Application\nName=App " + QByteArray::number(i) + "\nExec=true\nCategories=Utility;\n");
        }
        MenuStore store;
        QVERIFY(store.edit([](MenuDocument document) {
            return std::optional(MenuEdits::removeApp(std::move(document), QStringLiteral("exit-1.desktop"), QStringLiteral("Utilities/")));
        }));
        QFile::remove(store.menuFile());
    }
};

QTEST_GUILESS_MAIN(TestMenuRebuildExit)

#include "test_menurebuildexit.moc"
