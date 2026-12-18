/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "documentinfo.h"

#include <KFileItem>
#include <KIO/StatJob>

#include <QCoreApplication>

#include <utility>

namespace
{
// An answer older than this is still shown, but looked up again: a file
// deleted since leaves the favourites, as when it was checked on every read.
constexpr qint64 kFreshMs = 30000;
}

DocumentInfo *DocumentInfo::instance()
{
    static DocumentInfo *info = new DocumentInfo(QCoreApplication::instance());
    return info;
}

DocumentInfo::DocumentInfo(QObject *parent)
    : QObject(parent)
{
}

std::optional<DocumentInfo::Info> DocumentInfo::known(const QUrl &url)
{
    const auto it = m_known.constFind(url);
    if (it == m_known.constEnd()) {
        request(url);
        return std::nullopt;
    }
    if (it->age.elapsed() > kFreshMs) {
        request(url);
    }
    return it->info;
}

void DocumentInfo::revalidate()
{
    const QList<QUrl> urls = m_known.keys();
    for (const QUrl &url : urls) {
        request(url);
    }
}

void DocumentInfo::request(const QUrl &url)
{
    if (m_pending.contains(url)) {
        return;
    }
    m_pending.insert(url);
    auto *job = KIO::stat(url, KIO::StatJob::SourceSide, KIO::StatBasic | KIO::StatMimeType, KIO::HideProgressInfo);
    connect(job, &KJob::result, this, [this, url, job]() {
        m_pending.remove(url);
        Info info;
        // A file that is gone (or unreadable) is a dead favourite; any other
        // error says nothing about it - keep what was known.
        if (job->error() == KIO::ERR_DOES_NOT_EXIST) {
            info.exists = false;
        } else if (job->error()) {
            if (m_known.contains(url)) {
                m_known[url].age.start();
            }
            return;
        } else {
            info.icon = KFileItem(job->statResult(), url).iconName();
        }
        Entry &entry = m_known[url];
        const bool same = entry.age.isValid() && entry.info.exists == info.exists && entry.info.icon == info.icon;
        entry.info = std::move(info);
        entry.age.start();
        if (!same) {
            Q_EMIT changed(url);
        }
    });
}
