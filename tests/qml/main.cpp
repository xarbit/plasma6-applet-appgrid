/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "core/qmltypes.h"
#include "favorites/favoritesgroupedmodel.h"
#include "menu/categoryrowsmodel.h"
#include "state/favoritesfolderlogic.h"
#include "state/launchstatestore.h"
#include "stubappmodel.h"
#include "usage/appusage.h"

#include <KLocalizedQmlContext>
#include <KLocalizedString>
#include <KSharedConfig>

#include <QQmlContext>
#include <QQmlEngine>

#include <QAbstractListModel>
#include <QApplication>
#include <QObject>
#include <QPointingDevice>
#include <QQuickItem>
#include <QQuickWindow>
#include <QWheelEvent>
#include <QtQuickTest>

// What a touchpad sends for a two-finger scroll, which the QML TestCase's
// mouseWheel (a mouse's angle steps) does not: pixel deltas from a touchpad
// device, in phases - begin (no delta), updates, end (no delta). Qt hands a
// phase on to what took its beginning (QA 2026-12-14, QA8).
class TouchpadInput : public QObject
{
    Q_OBJECT

public:
    using QObject::QObject;

    Q_INVOKABLE void scroll(QQuickItem *item, qreal x, qreal y, qreal dx, qreal dy, int steps)
    {
        QQuickWindow *window = item ? item->window() : nullptr;
        if (!window) {
            return;
        }
        const QPointF pos = item->mapToScene(QPointF(x, y));
        const QPointF global = window->mapToGlobal(pos);
        const auto send = [&](QPointF delta, Qt::ScrollPhase phase) {
            QWheelEvent
                event(pos, global, delta.toPoint(), (delta * 2).toPoint(), Qt::NoButton, Qt::NoModifier, phase, false, Qt::MouseEventNotSynthesized, device());
            QCoreApplication::sendEvent(window, &event);
        };
        send({}, Qt::ScrollBegin);
        for (int i = 0; i < steps; ++i) {
            send({dx, dy}, Qt::ScrollUpdate);
        }
        send({}, Qt::ScrollEnd);
    }

private:
    static const QPointingDevice *device()
    {
        static const QPointingDevice touchpad(QStringLiteral("test touchpad"),
                                              4242,
                                              QInputDevice::DeviceType::TouchPad,
                                              QPointingDevice::PointerType::Finger,
                                              QInputDevice::Capability::Position | QInputDevice::Capability::Scroll | QInputDevice::Capability::PixelScroll,
                                              2,
                                              0);
        return &touchpad;
    }
};

// The application's reading direction, for the right-to-left tests
// (review 2026-12-14 second round, F21-DS).
class LayoutDirection : public QObject
{
    Q_OBJECT

public:
    using QObject::QObject;

    Q_INVOKABLE void setRightToLeft(bool rtl)
    {
        QGuiApplication::setLayoutDirection(rtl ? Qt::RightToLeft : Qt::LeftToRight);
    }
};

// Rows brought up to date the way UnifiedSearchModel does it: rows go or
// come at the end, the others are filled anew in place.
class SearchRowsModel : public QAbstractListModel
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
            {Qt::UserRole + 10, "section"},
        };
        return names;
    }
    Q_INVOKABLE QVariantMap get(int row) const
    {
        return row >= 0 && row < m_rows.size() ? m_rows.at(row).toMap() : QVariantMap();
    }
    Q_INVOKABLE void rebuild(const QVariantList &rows)
    {
        const int before = rowCount();
        const int after = int(rows.size());
        if (after < before) {
            beginRemoveRows({}, after, before - 1);
            m_rows = rows;
            endRemoveRows();
        } else if (after > before) {
            beginInsertRows({}, before, after - 1);
            m_rows = rows;
            endInsertRows();
        } else {
            m_rows = rows;
        }
        if (const int kept = std::min(before, after); kept > 0) {
            Q_EMIT dataChanged(index(0), index(kept - 1));
        }
    }

private:
    QVariantList m_rows;
};

// A fresh favourites grid model per test, each its own: the drop tests
// change the layout, and the shared testFavoritesGrouped is the panel tests'.
class GroupedModels : public QObject, public FavoritesBackend
{
    Q_OBJECT
    // What the stores asked KActivities since the last make(): "add <id>",
    // "remove <id>", in the stored spelling.
    Q_PROPERTY(QStringList log MEMBER m_log)

public:
    using QObject::QObject;

    void link(const FavoriteKey &key) override
    {
        m_log.append(QStringLiteral("add ") + key.stored());
    }
    void unlink(const FavoriteKey &key) override
    {
        m_log.append(QStringLiteral("remove ") + key.stored());
    }
    void pinToActivities(const FavoriteKey &key, const QStringList &activityIds) override
    {
        m_log.append(QStringLiteral("pin ") + key.stored() + QLatin1Char(' ') + activityIds.join(QLatin1Char(',')));
    }

    /** A model of a store of its own holding @p folders ({id, name,
     *  members}), the top-level @p tokens ("folder:<id>", "app:<sid>") and
     *  the @p favorites; its writes go to log. */
    Q_INVOKABLE FavoritesGroupedModel *make(const QVariantList &folders, const QStringList &tokens, const QStringList &favorites)
    {
        m_log.clear();
        // Parented to the factory: the store outlives its model.
        auto *store = new FavoritesStore(this, this);
        auto *model = new FavoritesGroupedModel(store, this);
        FavoritesFolderLogic::Layout layout;
        for (const QVariant &entry : folders) {
            const QVariantMap map = entry.toMap();
            FavoritesFolderLogic::Folder folder;
            folder.id = map.value(QStringLiteral("id")).toString();
            folder.name = map.value(QStringLiteral("name")).toString();
            folder.members = map.value(QStringLiteral("members")).toStringList();
            layout.folders.append(folder);
        }
        layout.tokens = tokens;
        store->setStoredArrangement(layout);
        store->setMembers(favorites);
        return model;
    }

private:
    QStringList m_log;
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
        engine->rootContext()->setContextProperty(QStringLiteral("rebuildingModel"), new SearchRowsModel(engine));
        engine->rootContext()->setContextProperty(QStringLiteral("touchpad"), new TouchpadInput(engine));
        // A controller's usage history, empty: a bridge that has it on.
        engine->rootContext()->setContextProperty(QStringLiteral("testUsage"), new AppUsage(engine));
        engine->rootContext()->setContextProperty(QStringLiteral("layoutDirection"), new LayoutDirection(engine));
        // A real favourites grid model, for the panel's folder tests: a
        // folder of two apps, then two apps.
        // The factory first: it is the backend of every test store, this
        // one's too (its log is what the stores linked).
        auto *factory = new GroupedModels(engine);
        engine->rootContext()->setContextProperty(QStringLiteral("groupedModels"), factory);
        auto *store = new FavoritesStore(factory, engine);
        auto *grouped = new FavoritesGroupedModel(store, engine);
        FavoritesFolderLogic::Folder folder;
        folder.id = QStringLiteral("f1");
        folder.name = QStringLiteral("Folder");
        folder.members = {QStringLiteral("a.desktop"), QStringLiteral("b.desktop")};
        store->setStoredArrangement({{folder}, {QStringLiteral("folder:f1"), QStringLiteral("app:c.desktop"), QStringLiteral("app:d.desktop")}});
        store->setMembers({QStringLiteral("a.desktop"), QStringLiteral("b.desktop"), QStringLiteral("c.desktop"), QStringLiteral("d.desktop")});
        engine->rootContext()->setContextProperty(QStringLiteral("testFavoritesGrouped"), grouped);
        // The real category rows over many apps in twelve categories of
        // different sizes, for the sections' scrolling: as the panel has it.
        auto *rowsSource = new StubAppModel(engine);
        QVector<StubApp> apps;
        // The last two short: their headers never reach the top.
        const QList<int> sizes{3, 9, 1, 14, 5, 22, 2, 7, 30, 4, 2, 1};
        for (int category = 0; category < sizes.size(); ++category) {
            for (int i = 0; i < sizes.at(category); ++i) {
                const QString id = QStringLiteral("c%1-%2.desktop").arg(category).arg(i);
                apps.append({id, QStringLiteral("app"), {}, {QStringLiteral("C%1").arg(category)}, {}, id, {}, {}, {}});
            }
        }
        rowsSource->setApps(apps);
        auto *rows = new CategoryRowsModel(engine);
        rows->setSourceModel(rowsSource);
        engine->rootContext()->setContextProperty(QStringLiteral("testCategoryRows"), rows);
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
