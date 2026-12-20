/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include <KService>
#include <KServiceAction>

#include <QList>
#include <QString>
#include <QUrl>
#include <QVariantMap>

#include <optional>

/**
 * @brief What an id the launcher shows stands for, and how to show and start it.
 *
 * One place resolves every kind of id: a storage id, bare or with the
 * "applications:" scheme; a jump-list action ("…?action=<name>", #64); or a
 * document favourite (a local path or a URL).
 */
namespace AppResolver
{
struct Target {
    KService::Ptr service;
    // Set for a jump-list action of service.
    std::optional<KServiceAction> action;
    // Set for a document instead of service.
    QUrl documentUrl;
    // A document that is a .desktop file (#243): an application, run - by
    // KIO, which asks the user to trust it unless KDE already does - or a
    // link, whose URL is opened. Else a document opens as a file.
    bool desktopApplication = false;
    QUrl desktopLink;
    QString name;
    QString icon;

    /** An installed app or action, or a document that exists. */
    [[nodiscard]] bool isValid() const
    {
        return service || documentUrl.isValid();
    }
};

/** Resolve @p id. An uninstalled app or a deleted local file is invalid. */
[[nodiscard]] Target resolve(const QString &id);

/** The installed app @p id stands for: the role's default for preferred://,
 *  the app of a jump-list action; null for a document or an unknown id. The
 *  one way from an id to its app's service - KService::serviceByStorageId()
 *  makes a "service" of any existing file, so a document must never reach
 *  it (QA 2026-12-15, QA16: a PDF offered "Manage in Discover"). */
[[nodiscard]] KService::Ptr serviceOf(const QString &id);

/** The jump-list actions of @p service that have a label. */
[[nodiscard]] QList<KServiceAction> actions(const KService::Ptr &service);

/** For a jump-list action @p id, the fields a tile shows for it, under the
 *  keys the app model's rows give an app (name, iconName, desktopFile — the
 *  parent app's, so it launches —, storageId, genericName, comment,
 *  installSource). Empty when @p id is not an installed app's action. */
[[nodiscard]] QVariantMap actionData(const QString &id);
}
