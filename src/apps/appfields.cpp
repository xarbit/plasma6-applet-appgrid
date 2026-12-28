/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "apps/appfields.h"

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
        {Categories, "categories"},
        {Keywords, "keywords"},
        {OutsideMenu, "outsideMenu"},
        {MenuPositions, "menuPositions"},
        {CategoryNames, "categoryNames"},
        {Folders, "folders"},
        {SearchTerms, "searchTerms"},
        {RelatedTerms, "relatedTerms"},
        {KindTerms, "kindTerms"},
        {Native, "native"},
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

AppFields::Fields AppFields::fieldsAt(const QModelIndex &index)
{
    Fields fields;
    fields.name = index.data(Name).toString();
    fields.icon = index.data(IconName).toString();
    fields.genericName = index.data(GenericName).toString();
    fields.comment = index.data(Comment).toString();
    fields.desktopFile = index.data(DesktopFile).toString();
    fields.installSource = index.data(InstallSource).toString();
    return fields;
}

AppFields::Item AppFields::Item::at(const QModelIndex &index)
{
    return Item{fieldsAt(index), index.data(StorageId).toString(), index.row()};
}
