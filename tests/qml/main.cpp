/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "favoritesfolderlogic.h"
#include "favoritesgroupedmodel.h"
#include "launchstatestore.h"
#include "qmltypes.h"
#include "systemactions.h"

#include <KLocalizedQmlContext>
#include <KLocalizedString>
#include <KSharedConfig>

#include <QQmlContext>
#include <QQmlEngine>

#include <QAbstractListModel>
#include <QApplication>
#include <QObject>
#include <QtQuickTest>

// Rows rebuilt the way UnifiedSearchModel rebuilds them: a real model reset,
// bracketed by aboutToRebuild()/rebuilt(). A ListModel's clear() and
// append() are removals and inserts, which a ListView follows row by row -
// not what the search list meets (QA 2026-12-14, QA2).
class ResettingListModel : public QAbstractListModel
{
    Q_OBJECT

public:
    using QAbstractListModel::QAbstractListModel;

    int rowCount(const QModelIndex &parent = QModelIndex()) const override
    {
        return parent.isValid() ? 0 : int(m_rows.size());
    }
    QVariant data(const QModelIndex &index, int role) const override
    {
        if (!index.isValid() || index.row() >= m_rows.size()) {
            return {};
        }
        return m_rows.at(index.row()).toMap().value(QString::fromLatin1(roleNames().value(role)));
    }
    QHash<int, QByteArray> roleNames() const override
    {
        static const QHash<int, QByteArray> names{
            {Qt::UserRole + 1, "name"},
            {Qt::UserRole + 2, "subtext"},
            {Qt::UserRole + 3, "iconName"},
            {Qt::UserRole + 4, "resultType"},
            {Qt::UserRole + 5, "sourceIndex"},
            {Qt::UserRole + 6, "category"},
            {Qt::UserRole + 7, "installSource"},
            {Qt::UserRole + 8, "storageId"},
            {Qt::UserRole + 9, "desktopFile"},
        };
        return names;
    }
    Q_INVOKABLE QVariantMap get(int row) const
    {
        return row >= 0 && row < m_rows.size() ? m_rows.at(row).toMap() : QVariantMap();
    }
    Q_INVOKABLE void rebuild(const QVariantList &rows)
    {
        Q_EMIT aboutToRebuild();
        beginResetModel();
        m_rows = rows;
        endResetModel();
        Q_EMIT rebuilt();
    }

Q_SIGNALS:
    void aboutToRebuild();
    void rebuilt();

private:
    QVariantList m_rows;
};

// The shared QML imports dev.xarbit.appgrid.models for the C++ enums, which
// the applets and the daemon register at startup; do the same here.
class Setup : public QObject
{
    Q_OBJECT

public Q_SLOTS:
    void applicationAvailable()
    {
        AppGridQml::registerTypes();
    }

    // The real directory lister, for the tests that must not stub it (the
    // file browser end to end).
    void qmlEngineAvailable(QQmlEngine *engine)
    {
        // i18n() and friends, as plasmashell and the daemon give them - in
        // English whatever the system's language, so the tests that compare
        // a text compare the source string (on a German desktop they read
        // the installed translation and failed; review 2026-12-13 E1).
        KLocalizedString::setLanguages({QStringLiteral("en_US")});
        KLocalization::setupLocalizedContext(engine);
        engine->rootContext()->setContextProperty(QStringLiteral("realSystemActions"), new SystemActions(engine));
        engine->rootContext()->setContextProperty(QStringLiteral("rebuildingModel"), new ResettingListModel(engine));
        // A real favourites grid model, for the panel's folder tests: a
        // folder of two apps, then two apps.
        auto *grouped = new FavoritesGroupedModel(engine);
        FavoritesFolderLogic::Folder folder;
        folder.id = QStringLiteral("f1");
        folder.name = QStringLiteral("Folder");
        folder.members = {QStringLiteral("a.desktop"), QStringLiteral("b.desktop")};
        grouped->setStoredLayout({{folder}, {QStringLiteral("folder:f1"), QStringLiteral("app:c.desktop"), QStringLiteral("app:d.desktop")}});
        grouped->setFavorites({QStringLiteral("a.desktop"), QStringLiteral("b.desktop"), QStringLiteral("c.desktop"), QStringLiteral("d.desktop")});
        engine->rootContext()->setContextProperty(QStringLiteral("testFavoritesGrouped"), grouped);
        // A real launch state store, in memory (an empty name with SimpleConfig
        // writes no file).
        engine->rootContext()->setContextProperty(QStringLiteral("memoryLaunchState"),
                                                  new LaunchStateStore(KSharedConfig::openConfig(QString(), KConfig::SimpleConfig), {}, engine));
    }
};

// A QApplication, as plasmashell and the daemon: the native menus
// (PlasmaExtras.Menu, #209) are QMenus.
int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    Setup setup;
    return quick_test_main_with_setup(argc, argv, "appgrid_qml", QUICK_TEST_SOURCE_DIR, &setup);
}

#include "main.moc"
