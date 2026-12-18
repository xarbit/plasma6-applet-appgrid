/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include <QElapsedTimer>
#include <QHash>
#include <QObject>
#include <QSet>
#include <QUrl>

#include <optional>

/**
 * What a document favourite's file is - whether it still exists, and its
 * icon - learnt through KIO, off the GUI thread. AppResolver runs in every
 * model's data() and filter: a stat() or a content read there blocked the
 * launcher (and plasmashell) on a dead network mount (review 2026-12-13,
 * A1-DS). One per process.
 *
 * known() answers from what was learnt; a URL it does not know yet, or
 * learnt more than a while ago, is looked up in the background, and
 * changed() says when the answer arrives - the models then read again.
 */
class DocumentInfo : public QObject
{
    Q_OBJECT

public:
    struct Info {
        bool exists = true;
        QString icon;
    };

    static DocumentInfo *instance();

    /** What is known of the local file @p url, if anything; asks KIO (again)
     *  when it is not known, or not lately. */
    [[nodiscard]] std::optional<Info> known(const QUrl &url);

    /** Ask KIO again about every file known, in the background: one deleted
     *  or moved to the trash since is learnt gone, one back is learnt there
     *  (changed() for each that is different). known() asks only when it is
     *  called, and what shows a document - the favourites' filter, the
     *  grids' cached fields - does not call it again on its own (#243). */
    void revalidate();

Q_SIGNALS:
    /** What is known of @p url changed. */
    void changed(const QUrl &url);

private:
    explicit DocumentInfo(QObject *parent = nullptr);

    void request(const QUrl &url);

    struct Entry {
        Info info;
        QElapsedTimer age;
    };
    QHash<QUrl, Entry> m_known;
    QSet<QUrl> m_pending;
};
