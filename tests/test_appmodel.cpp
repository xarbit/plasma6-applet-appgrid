/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Regression guard for issue #103: AppModel must not refresh icons via
    QIcon::setThemeName(QIcon::themeName()). That was the old fix for #86
    (icon file replaced on disk), but it sets a *global* override on Qt's
    icon engine, locking the theme name across the whole plasmashell process
    and blocking subsequent system icon-theme switches from propagating.

    The icon-theme / icon-file refresh now lives in AppFilterModel (an
    iconGeneration counter the delegates watch to force an in-place reload);
    see test_appfiltermodel. That the setThemeName hammer does not return is
    the CTest no_icon_theme_override's (tests/CMakeLists.txt).
*/

#include "apps/appfiltermodel.h"
#include "apps/appmodel.h"
#include "apps/documentinfo.h"

#include <KSycoca>
#include <QAbstractItemModelTester>
#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QRegularExpression>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>

class AppModelTest : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    void initTestCase();
    void cleanupTestCase();
    /// The grid follows the menu: an app the menu doesn't list stays out.
    void appTheMenuLeavesOutIsNotListed();
    /// Issue #224: a favourite the menu doesn't list (a Brave webapp with no
    /// Categories= under a menu without a catch-all) is still served, flagged
    /// as outside the menu, as soon as it becomes a favourite.
    void favouriteTheMenuLeavesOutIsServed();
    /// ...and the filter model shows it among the favourites only.
    void favouriteOutsideTheMenuShowsOnlyInFavourites();
    void reorderingFavouritesDoesNotReload();
    /// A file favourite is not an app: it is never read as a desktop entry
    /// (KService parsed a favourite PDF as one on every favourites change).
    void fileFavouriteIsNotReadAsADesktopEntry();
    void aGoneFileLeavesTheSearch();
    void aFavouriteByAnotherNameIsOneRow();

private:
    [[nodiscard]] static int rowOf(const AppModel &model, const QString &storageId);
    QString m_applicationsDir;
};

namespace
{
const QString kUncategorisedId = QStringLiteral("appgrid-test-webapp.desktop");
const QString kCategorisedId = QStringLiteral("appgrid-test-tool.desktop");

void writeDesktopFile(const QString &path, const QByteArray &extraLines)
{
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
    file.write("[Desktop Entry]\nType=Application\nName=AppGrid Test App\nExec=true\n" + extraLines);
}
}

void AppModelTest::initTestCase()
{
    // A menu file that doesn't exist: the menu places no app at all, the way a
    // distro menu without an "Unallocated" catch-all leaves out an app with no
    // categories (#224).
    qputenv("XDG_MENU_PREFIX", "appgrid-test-nonexistent-");

    m_applicationsDir = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + QStringLiteral("/applications");
    QVERIFY(QDir().mkpath(m_applicationsDir));
    writeDesktopFile(m_applicationsDir + QLatin1Char('/') + kUncategorisedId, QByteArray());
    writeDesktopFile(m_applicationsDir + QLatin1Char('/') + kCategorisedId, "Categories=Utility;\n");
    KSycoca::self()->ensureCacheValid();
}

void AppModelTest::cleanupTestCase()
{
    QFile::remove(m_applicationsDir + QLatin1Char('/') + kUncategorisedId);
    QFile::remove(m_applicationsDir + QLatin1Char('/') + kCategorisedId);
}

int AppModelTest::rowOf(const AppModel &model, const QString &storageId)
{
    for (int row = 0; row < model.rowCount(); ++row) {
        if (model.index(row).data(AppModel::StorageIdRole).toString() == storageId) {
            return row;
        }
    }
    return -1;
}

void AppModelTest::appTheMenuLeavesOutIsNotListed()
{
    AppModel model;
    // The model contract, checked on every change (review 2026-12-13, A9-DS).
    QAbstractItemModelTester tester(&model, QAbstractItemModelTester::FailureReportingMode::QtTest);
    QVERIFY(QMetaObject::invokeMethod(&model, "reload"));
    QCOMPARE(rowOf(model, kUncategorisedId), -1);
    QCOMPARE(rowOf(model, kCategorisedId), -1);
}

void AppModelTest::favouriteTheMenuLeavesOutIsServed()
{
    AppModel model;
    // The model contract, checked on every change (review 2026-12-13, A9-DS).
    QAbstractItemModelTester tester(&model, QAbstractItemModelTester::FailureReportingMode::QtTest);
    QVERIFY(QMetaObject::invokeMethod(&model, "reload"));
    model.setFavoriteApps({kUncategorisedId, QStringLiteral("not-installed.desktop")});

    const int row = rowOf(model, kUncategorisedId);
    QVERIFY2(row >= 0, "a favourite the menu leaves out must be served");
    QVERIFY(model.index(row).data(AppModel::OutsideMenuRole).toBool());
    QCOMPARE(rowOf(model, QStringLiteral("not-installed.desktop")), -1);
    QVERIFY(!model.categories().contains(QStringLiteral("Other")));

    model.setFavoriteApps({});
    QCOMPARE(rowOf(model, kUncategorisedId), -1);
}

void AppModelTest::fileFavouriteIsNotReadAsADesktopEntry()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString document = dir.filePath(QStringLiteral("invoice.pdf"));
    QFile file(document);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write("%PDF-1.4\nnot an ini file\n");
    file.close();

    AppModel model;
    // The model contract, checked on every change (review 2026-12-13, A9-DS).
    QAbstractItemModelTester tester(&model, QAbstractItemModelTester::FailureReportingMode::QtTest);
    QVERIFY(QMetaObject::invokeMethod(&model, "reload"));
    QTest::failOnWarning(QRegularExpression(QStringLiteral("desktop entry file|KConfigIni")));
    model.setFavoriteApps({document});
    // A row (#243: the search finds it among the apps), never read as a
    // desktop entry; out of the menu's apps, and no installed app.
    const int row = rowOf(model, document);
    QVERIFY(row >= 0);
    QVERIFY(model.index(row).data(AppModel::OutsideMenuRole).toBool());
    QCOMPARE(model.index(row).data(AppModel::NameRole).toString(), QStringLiteral("invoice.pdf"));
    QCOMPARE(model.index(row).data(AppModel::CommentRole).toString(), document);
    QVERIFY(!model.storageIds().contains(document));
}

// A file favourite the search found leaves it once KIO says it is gone
// (#243): DocumentInfo learns it, the row is read again, the filter drops it.
void AppModelTest::aGoneFileLeavesTheSearch()
{
    QTemporaryDir dir;
    const QString document = dir.filePath(QStringLiteral("kobold-notes.txt"));
    QFile file(document);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.close();
    AppModel model;
    QVERIFY(QMetaObject::invokeMethod(&model, "reload"));
    model.setFavoriteApps({document});
    AppFilterModel filter;
    filter.setSourceModel(&model);
    filter.setFavoriteApps({document});
    filter.setSearchText(QStringLiteral("kobold"));
    const auto found = [&filter, &document] {
        for (int row = 0; row < filter.rowCount(); ++row) {
            if (filter.index(row, 0).data(AppModel::StorageIdRole).toString() == document) {
                return true;
            }
        }
        return false;
    };
    QVERIFY(found());
    QVERIFY(QFile::remove(document));
    DocumentInfo::instance()->revalidate({QUrl::fromLocalFile(document)});
    QTRY_VERIFY(!found());
    // Gone when the row is made, then back: found again (back is back).
    model.setFavoriteApps({});
    model.setFavoriteApps({document});
    QVERIFY(!found());
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.close();
    DocumentInfo::instance()->revalidate({QUrl::fromLocalFile(document)});
    QTRY_VERIFY(found());
}

void AppModelTest::favouriteOutsideTheMenuShowsOnlyInFavourites()
{
    AppModel model;
    // The model contract, checked on every change (review 2026-12-13, A9-DS).
    QAbstractItemModelTester tester(&model, QAbstractItemModelTester::FailureReportingMode::QtTest);
    QVERIFY(QMetaObject::invokeMethod(&model, "reload"));
    AppFilterModel filter;
    filter.setSourceModel(&model);
    filter.setFavoriteApps({kUncategorisedId});

    const auto shown = [&filter] {
        for (int row = 0; row < filter.rowCount(); ++row) {
            if (filter.index(row, 0).data(AppModel::StorageIdRole).toString() == kUncategorisedId) {
                return true;
            }
        }
        return false;
    };
    QVERIFY(!shown());
    filter.setShowFavoritesOnly(true);
    QVERIFY(shown());
    filter.setSortFavoritesAlphabetically(true);
    QVERIFY(shown());
}

// A reorder of the favourites changes nothing the app model shows: no reload
// of the whole menu (review 2026-12-14, A3-GLM). A favourite the menu leaves
// out, added or removed, is its own row: inserted or removed, not a reset
// and a new walk of the menu (review 2026-12-15, A3-SO (b)).
void AppModelTest::reorderingFavouritesDoesNotReload()
{
    AppModel model;
    QAbstractItemModelTester tester(&model, QAbstractItemModelTester::FailureReportingMode::QtTest);
    QVERIFY(QMetaObject::invokeMethod(&model, "reload"));
    model.setFavoriteApps({kUncategorisedId, kCategorisedId});
    QSignalSpy resets(&model, &QAbstractItemModel::modelReset);
    QSignalSpy removed(&model, &QAbstractItemModel::rowsRemoved);
    model.setFavoriteApps({kCategorisedId, kUncategorisedId});
    QCOMPARE(resets.count(), 0);
    model.setFavoriteApps({kCategorisedId});
    QCOMPARE(resets.count(), 0);
    QCOMPARE(removed.count(), 1);
    QCOMPARE(rowOf(model, kUncategorisedId), -1);
    QVERIFY(rowOf(model, kCategorisedId) >= 0);
    model.setFavoriteApps({kUncategorisedId});
    QCOMPARE(resets.count(), 0);
    QVERIFY(rowOf(model, kUncategorisedId) >= 0);
    QCOMPARE(rowOf(model, kCategorisedId), -1);
}

// KService takes an app by its menu id or its desktop name: a favourite
// stored by another name (another launcher's
// spelling) was a second row of the same app, compared by the stored
// string, not by the app it names (review 2026-12-15, A6-SO).
void AppModelTest::aFavouriteByAnotherNameIsOneRow()
{
    AppModel model;
    QVERIFY(QMetaObject::invokeMethod(&model, "reload"));
    // The same app by its desktop name (a path is a document's id).
    model.setFavoriteApps({kUncategorisedId, QStringLiteral("appgrid-test-webapp")});
    int rows = 0;
    for (int row = 0; row < model.rowCount(); ++row) {
        rows += model.index(row).data(AppModel::StorageIdRole).toString() == kUncategorisedId;
    }
    QCOMPARE(rows, 1);
}

// Custom main because QTEST_MAIN selects QApplication when QtWidgets is
// linked; we only need QGuiApplication (KIconLoader requires Gui, not
// Widgets) and want zero link-time dependency on QtWidgets.
int main(int argc, char *argv[])
{
    QStandardPaths::setTestModeEnabled(true);
    QGuiApplication app(argc, argv);
    AppModelTest test;
    return QTest::qExec(&test, argc, argv);
}

#include "test_appmodel.moc"
