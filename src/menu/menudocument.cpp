/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "menu/menudocument.h"

#include <QDomImplementation>

#include <algorithm>

namespace
{
const QString kMenu = QStringLiteral("Menu");
const QString kName = QStringLiteral("Name");
const QString kMove = QStringLiteral("Move");

// The direct child <Menu> of @p parent named @p name.
QDomElement childMenu(const QDomElement &parent, const QString &name)
{
    for (QDomElement menu = parent.firstChildElement(kMenu); !menu.isNull(); menu = menu.nextSiblingElement(kMenu)) {
        if (MenuDocument::childText(menu, kName) == name) {
            return menu;
        }
    }
    return {};
}

QStringList segments(const QString &path)
{
    return path.split(QLatin1Char('/'), Qt::SkipEmptyParts);
}
}

MenuDocument::MenuDocument()
{
    // The DOCTYPE of the menu specification, 1.0.
    const QDomDocumentType type = QDomImplementation().createDocumentType(kMenu,
                                                                          QStringLiteral("-//freedesktop//DTD Menu 1.0//EN"),
                                                                          QStringLiteral("http://www.freedesktop.org/standards/menu-spec/menu-1.0.dtd"));
    m_document = QDomImplementation().createDocument(QString(), kMenu, type);
}

MenuDocument::MenuDocument(const MenuDocument &other)
    : m_document(other.m_document.cloneNode(true).toDocument())
{
}

MenuDocument &MenuDocument::operator=(const MenuDocument &other)
{
    if (this != &other) {
        m_document = other.m_document.cloneNode(true).toDocument();
    }
    return *this;
}

std::optional<MenuDocument> MenuDocument::parse(const QByteArray &content)
{
    MenuDocument document;
    if (!document.m_document.setContent(content) || document.m_document.documentElement().tagName() != kMenu) {
        return std::nullopt;
    }
    return document;
}

QByteArray MenuDocument::serialize() const
{
    return m_document.toByteArray(1);
}

QDomElement MenuDocument::root() const
{
    return m_document.documentElement();
}

QDomElement MenuDocument::menu(const QString &path) const
{
    return menus(path).value(0);
}

bool MenuDocument::hasLayout(const QString &path) const
{
    const QList<QDomElement> all = menus(path);
    return std::any_of(all.cbegin(), all.cend(), [](const QDomElement &element) {
        return !element.firstChildElement(QStringLiteral("Layout")).isNull();
    });
}

QList<QDomElement> MenuDocument::menus(const QString &path) const
{
    QList<QDomElement> level{root()};
    for (const QString &name : segments(path)) {
        QList<QDomElement> next;
        for (const QDomElement &parent : std::as_const(level)) {
            for (QDomElement candidate = parent.firstChildElement(kMenu); !candidate.isNull(); candidate = candidate.nextSiblingElement(kMenu)) {
                if (childText(candidate, kName) == name) {
                    next.append(candidate);
                }
            }
        }
        level = next;
    }
    return level;
}

QDomElement MenuDocument::ensureMenu(const QString &path)
{
    if (QDomElement found = menu(path); !found.isNull()) {
        return found;
    }
    QDomElement parent = root();
    for (const QString &name : segments(path)) {
        QDomElement child = childMenu(parent, name);
        if (child.isNull()) {
            child = m_document.createElement(kMenu);
            QDomElement nameElement = m_document.createElement(kName);
            nameElement.appendChild(m_document.createTextNode(name));
            child.appendChild(nameElement);
            parent.appendChild(child);
        }
        parent = child;
    }
    return parent;
}

QList<MenuDocument::Move> MenuDocument::moves() const
{
    QList<Move> out;
    // Depth first, so the moves come in the file's order.
    const auto collect = [&out](const auto &self, const QDomElement &menu, const QString &path) -> void {
        for (QDomElement child = menu.firstChildElement(); !child.isNull(); child = child.nextSiblingElement()) {
            if (child.tagName() == kMove) {
                const QString from = childText(child, QStringLiteral("Old"));
                const QString to = childText(child, QStringLiteral("New"));
                if (!from.isEmpty() && !to.isEmpty()) {
                    out.append({normalizedPath(path + from), normalizedPath(path + to), child});
                }
            } else if (child.tagName() == kMenu) {
                self(self, child, path + childText(child, kName) + QLatin1Char('/'));
            }
        }
    };
    collect(collect, root(), QString());
    return out;
}

QHash<QString, bool> MenuDocument::unallocatedMarks(QHash<QString, bool> marks) const
{
    // Depth first: in the file's order, so the last mark of a path wins.
    const auto collect = [&marks](const auto &self, const QDomElement &menu, const QString &path) -> void {
        for (QDomElement child = menu.firstChildElement(); !child.isNull(); child = child.nextSiblingElement()) {
            if (child.tagName() == QLatin1String("OnlyUnallocated")) {
                marks.insert(path, true);
            } else if (child.tagName() == QLatin1String("NotOnlyUnallocated")) {
                marks.insert(path, false);
            } else if (child.tagName() == kMenu) {
                self(self, child, path + childText(child, kName) + QLatin1Char('/'));
            }
        }
    };
    collect(collect, root(), QString());
    return marks;
}

QString MenuDocument::normalizedPath(const QString &path)
{
    const QStringList parts = segments(path);
    return parts.isEmpty() ? QString() : parts.join(QLatin1Char('/')) + QLatin1Char('/');
}

QString MenuDocument::childText(const QDomElement &parent, const QString &tag)
{
    return parent.firstChildElement(tag).text().trimmed();
}
