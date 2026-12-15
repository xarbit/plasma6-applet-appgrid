/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "appfields.h"

QHash<int, QByteArray> AppFields::roleNames()
{
    return {
        {Name, "name"},
        {IconName, "iconName"},
        {GenericName, "genericName"},
        {Comment, "comment"},
        {DesktopFile, "desktopFile"},
        {StorageId, "storageId"},
        {InstallSource, "installSource"},
        {Category, "category"},
        {Categories, "categories"},
        {Keywords, "keywords"},
        {OutsideMenu, "outsideMenu"},
        {MenuPosition, "menuPosition"},
        {CategoryNames, "categoryNames"},
        {Folders, "folders"},
    };
}

QVariant AppFields::value(const Fields &fields, const QString &storageId, int role)
{
    switch (role) {
    case Name:
        return fields.name;
    case IconName:
        return fields.icon;
    case GenericName:
        return fields.genericName;
    case Comment:
        return fields.comment;
    case DesktopFile:
        return fields.desktopFile;
    case StorageId:
        return storageId;
    case InstallSource:
        return fields.installSource;
    default:
        return {};
    }
}

QVariantMap AppFields::toMap(const Fields &fields, const QString &storageId)
{
    QVariantMap map;
    const QHash<int, QByteArray> names = roleNames();
    for (const int role : {Name, IconName, GenericName, Comment, DesktopFile, StorageId, InstallSource}) {
        map.insert(QString::fromLatin1(names.value(role)), value(fields, storageId, role));
    }
    return map;
}
