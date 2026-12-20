/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include <QByteArray>
#include <QDomDocument>
#include <QDomElement>
#include <QHash>
#include <QList>
#include <QString>

#include <optional>

/**
 * @brief The user's menu file (applications-kmenuedit.menu) in memory.
 *
 * A freedesktop menu document: its root <Menu> is merged into the system
 * menu's root, a <Menu> named like a system menu extends that menu. The
 * menu editing (docs/menu-editing.md) reads the whole file, changes a few
 * elements (MenuEdits) and writes the rest back as it found it - what
 * kmenuedit wrote included. No file I/O: MenuStore reads and writes.
 *
 * Menu paths are KServiceGroup's: the <Name>s from the root, each with a
 * trailing slash ("Utilities/", "Games/Arcade/"); the root is "".
 */
class MenuDocument
{
public:
    /** A file with nothing in it yet: the DOCTYPE and an empty root <Menu>. */
    MenuDocument();

    /** A copy is a document of its own: QDomDocument copies share their
     *  nodes, so an edit to a copy would change the original too. */
    MenuDocument(const MenuDocument &other);
    MenuDocument &operator=(const MenuDocument &other);
    MenuDocument(MenuDocument &&) noexcept = default;
    MenuDocument &operator=(MenuDocument &&) noexcept = default;
    ~MenuDocument() = default;

    /** @p content as a menu document, or nothing when it is no XML or its
     *  root is no <Menu> - such a file is never written over. */
    [[nodiscard]] static std::optional<MenuDocument> parse(const QByteArray &content);

    /** The file to write: indented by one space, as kmenuedit writes it, so
     *  a file kmenuedit wrote comes back unchanged. */
    [[nodiscard]] QByteArray serialize() const;

    [[nodiscard]] QDomElement root() const;

    /** The first of menus(@p path); null when there is none. */
    [[nodiscard]] QDomElement menu(const QString &path) const;

    /** Every <Menu> for @p path: a file may hold a menu more than once (KDE
     *  merges them), and what it says about an app or a layout may be in
     *  any of them. In the file's order. */
    [[nodiscard]] QList<QDomElement> menus(const QString &path) const;

    /** Whether one of menus(@p path) has a <Layout>: the group keeps an
     *  order of its own, else KDE sorts it by name. */
    [[nodiscard]] bool hasLayout(const QString &path) const;

    /** menu(), or made: the missing <Menu><Name>…</Name></Menu> added under
     *  the first menu of each name on the way.
     *  A name holds no '/': a new group's is made so first (MenuEdits). */
    QDomElement ensureMenu(const QString &path);

    /** A <Move>: the menu at @p from shows at @p to, both full paths. */
    struct Move {
        QString from;
        QString to;
        QDomElement element;
    };
    /** Every <Move> in the file, in its order, the paths made full: AppGrid
     *  writes them in the root, kmenuedit in the menu both paths share,
     *  relative to it. One without both paths is left out (and left in the
     *  file). */
    [[nodiscard]] QList<Move> moves() const;

    /** The menus this file marks as taking only the apps no other menu
     *  took (<OnlyUnallocated/>; Plasma's "Lost & Found"), by path: an app
     *  moved into one leaves the menu instead (KSycoca). @p marks holds
     *  what an earlier file said - a path to its mark - and the result is
     *  it with this file's said after it: the last <OnlyUnallocated/> or
     *  <NotOnlyUnallocated/> of a menu wins, as KDE merges them. */
    [[nodiscard]] QHash<QString, bool> unallocatedMarks(QHash<QString, bool> marks = {}) const;

    /** "Games/Arcade" or "Games/Arcade/" as "Games/Arcade/"; "" stays "". */
    [[nodiscard]] static QString normalizedPath(const QString &path);

    /** The text of @p parent's first child element named @p tag, trimmed. */
    [[nodiscard]] static QString childText(const QDomElement &parent, const QString &tag);

private:
    QDomDocument m_document;
};
