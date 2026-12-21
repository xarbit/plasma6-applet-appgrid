/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include "apps/webicons.h"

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
 *
 * What KIO says changed (KDirNotify: Dolphin deleting, trashing, renaming,
 * moving, restoring) is looked up again at once, for the files it touches
 * - one known, or in a directory that changed (#243). A file changed
 * without KIO (rm in a terminal) is learnt by revalidate() or when its
 * answer is old. At most kMaxKnown files are kept; past that the oldest
 * answer goes, and is asked again when wanted.
 */
class DocumentInfo : public QObject
{
    Q_OBJECT

public:
    /** What a .desktop file says of itself (#243), and whether KDE trusts
     *  it (KDesktopFile::isAuthorizedDesktopFile: in an applications or
     *  autostart directory, or marked executable by the user). Its name
     *  and icon are shown only when trusted: an untrusted file could call
     *  itself anything. */
    struct Desktop {
        enum Kind {
            Other,
            Application,
            Link,
        };
        Kind kind = Other;
        QString name;
        QString icon;
        QUrl link; // Type=Link: its URL=
        bool trusted = false;
        bool operator==(const Desktop &) const = default;
    };
    struct Info {
        bool exists = true;
        QString icon;
        QString mimeType; // as KIO's stat had it (a file)
        std::optional<Desktop> desktop; // a local .desktop file
        bool operator==(const Info &) const = default;
    };
    /** Whether web links' icons are fetched from their sites (the
     *  loadWebIcons setting, off by default): off, a web link causes no
     *  request at all and shows the system's browser icon. Switched,
     *  every web link known is learnt again. */
    void setWebIconsEnabled(bool enabled);
    /** An http(s) URL: a web link, whose favicon is learnt (#243). */
    [[nodiscard]] static bool isWebLink(const QUrl &url);
    /** What @p path says, read now (blocking: off the GUI thread only). */
    [[nodiscard]] static Desktop readDesktop(const QString &path);

    static DocumentInfo *instance();

    /** What is known of the local file @p url, if anything; asks KIO (again)
     *  when it is not known, or not lately. */
    [[nodiscard]] std::optional<Info> known(const QUrl &url);

    /** Ask KIO again about the files @p urls, in the background: one deleted
     *  or moved to the trash since is learnt gone, one back is learnt there
     *  (changed() for each that is different). known() asks only when it is
     *  called, and what shows a document - the favourites' filter, the
     *  grids' cached fields - does not call it again on its own (#243). Only
     *  those asked: not every file ever resolved (review 2026-12-18). */
    void revalidate(const QList<QUrl> &urls);
    /** @p url is being looked up now (tests). */
    [[nodiscard]] bool isPending(const QUrl &url) const
    {
        return m_pending.contains(url);
    }
    /** How many files are known (tests). */
    [[nodiscard]] int knownCount() const
    {
        return int(m_known.size());
    }
    static constexpr int kMaxKnown = 512;

Q_SIGNALS:
    /** What is known of @p url changed. */
    void changed(const QUrl &url);

private:
    explicit DocumentInfo(QObject *parent = nullptr);

    void request(const QUrl &url);
    // Ask again about every known file that is one of @p urls or inside one.
    void touched(const QList<QUrl> &urls);
    void touched(const QStringList &urls);
    // Store what was learnt of @p url and say so if it is news.
    void learnt(const QUrl &url, Info info);
    // Keep at most kMaxKnown: the oldest answer goes, never @p keep.
    void bound(const QUrl &keep);

    struct Entry {
        std::optional<Info> info; // none: asked, and KIO could not say
        QElapsedTimer age;
    };
    QHash<QUrl, Entry> m_known;
    QSet<QUrl> m_pending;
    // Asked again (revalidate()) while their stat was in flight: its answer
    // may be from before the change, so each is asked once more when it
    // lands - a file deleted right after it was favourited stayed.
    QSet<QUrl> m_askAgain;
    // A request answered (or failed): the next one, if one was asked for.
    void done(const QUrl &url);
    // Web links' icons.
    WebIcons m_webIcons;
    bool m_webIconsEnabled = false;
};
