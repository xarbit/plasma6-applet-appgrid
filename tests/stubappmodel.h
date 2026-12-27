/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Stub source model used by tests. Exposes the same role enum as AppModel
    but lets tests load arbitrary rows without touching KService/KSycoca.
*/

#pragma once

#include <QAbstractListModel>
#include <QVector>

#include "apps/appmodel.h"

struct StubApp {
    QString name;
    QString icon;
    QString desktopFile;
    QStringList categories;
    QString genericName;
    QString storageId;
    QStringList keywords;
    QString comment;
    QString installSource;
    // A favourite the XDG menu does not list (#224).
    bool outsideMenu = false;
    // Its place in the menu in each folder (#223), parallel to folders.
    QList<int> menuPositions = {};
    // The menu folders it sits in (AppEntry::folders).
    QStringList folders = {};
    // Words of its kind's other apps (AppEntry::relatedTerms).
    QStringList relatedTerms = {};
    // Its own kinds' words (AppEntry::kindTerms).
    QStringList kindTerms = {};
};

class StubAppModel : public QAbstractListModel
{
    Q_OBJECT
public:
    explicit StubAppModel(QObject *parent = nullptr)
        : QAbstractListModel(parent)
    {
    }

    void setApps(const QVector<StubApp> &apps)
    {
        beginResetModel();
        m_apps = apps;
        endResetModel();
    }

    int rowCount(const QModelIndex &parent = QModelIndex()) const override
    {
        return parent.isValid() ? 0 : m_apps.size();
    }

    QVariant data(const QModelIndex &index, int role) const override
    {
        if (!index.isValid() || index.row() < 0 || index.row() >= m_apps.size()) {
            return {};
        }
        const auto &app = m_apps[index.row()];
        switch (role) {
        case AppModel::NameRole:
            return app.name;
        case AppModel::IconRole:
            return app.icon;
        case AppModel::DesktopFileRole:
            return app.desktopFile;
        case AppModel::CategoriesRole:
            return app.categories;
        case AppModel::CategoryNamesRole: // no menu here: a key is its name
            return app.categories;
        case AppModel::FoldersRole:
            return app.folders;
        case AppModel::GenericNameRole:
            return app.genericName;
        case AppModel::StorageIdRole:
            return app.storageId;
        case AppModel::KeywordsRole:
            return app.keywords;
        case AppModel::CommentRole:
            return app.comment;
        case AppModel::InstallSourceRole:
            return app.installSource;
        case AppModel::OutsideMenuRole:
            return app.outsideMenu;
        case AppModel::MenuPositionsRole:
            return QVariant::fromValue(app.menuPositions);
        case AppModel::RelatedTermsRole:
            return app.relatedTerms;
        case AppModel::KindTermsRole:
            return app.kindTerms;
        }
        return {};
    }

private:
    QVector<StubApp> m_apps;
};
