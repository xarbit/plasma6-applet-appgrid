/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "menudocument.h"

#include <QDomImplementation>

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
    QDomElement menu = root();
    for (const QString &name : segments(path)) {
        menu = childMenu(menu, name);
        if (menu.isNull()) {
            return {};
        }
    }
    return menu;
}

QDomElement MenuDocument::ensureMenu(const QString &path)
{
    QDomElement menu = root();
    for (const QString &name : segments(path)) {
        QDomElement child = childMenu(menu, name);
        if (child.isNull()) {
            child = m_document.createElement(kMenu);
            QDomElement nameElement = m_document.createElement(kName);
            nameElement.appendChild(m_document.createTextNode(name));
            child.appendChild(nameElement);
            menu.appendChild(child);
        }
        menu = child;
    }
    return menu;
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

QString MenuDocument::normalizedPath(const QString &path)
{
    const QStringList parts = segments(path);
    return parts.isEmpty() ? QString() : parts.join(QLatin1Char('/')) + QLatin1Char('/');
}

QString MenuDocument::childText(const QDomElement &parent, const QString &tag)
{
    return parent.firstChildElement(tag).text().trimmed();
}
