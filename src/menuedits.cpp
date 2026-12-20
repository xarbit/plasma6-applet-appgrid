/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "menuedits.h"

namespace
{
const QString kName = QStringLiteral("Name");
const QString kInclude = QStringLiteral("Include");
const QString kExclude = QStringLiteral("Exclude");
const QString kFilename = QStringLiteral("Filename");
const QString kLayout = QStringLiteral("Layout");
const QString kMerge = QStringLiteral("Merge");
const QString kMenuname = QStringLiteral("Menuname");
const QString kMove = QStringLiteral("Move");
const QString kDeleted = QStringLiteral("Deleted");
const QString kNotDeleted = QStringLiteral("NotDeleted");

// A path as written in <Old> / <New> / <Menuname>: no trailing slash.
QString bare(const QString &path)
{
    return path.endsWith(QLatin1Char('/')) ? path.chopped(1) : path;
}

QString parentOf(const QString &path)
{
    const QString trimmed = bare(path);
    const qsizetype slash = trimmed.lastIndexOf(QLatin1Char('/'));
    return slash < 0 ? QString() : trimmed.left(slash + 1);
}

QString lastName(const QString &path)
{
    const QString trimmed = bare(path);
    return trimmed.mid(trimmed.lastIndexOf(QLatin1Char('/')) + 1);
}

QDomElement textElement(QDomDocument document, const QString &tag, const QString &text)
{
    QDomElement element = document.createElement(tag);
    element.appendChild(document.createTextNode(text));
    return element;
}

// Every direct child of @p menus' elements named @p tag removed.
void removeChildren(const QList<QDomElement> &menus, const QString &tag)
{
    for (QDomElement menu : menus) {
        for (QDomElement child = menu.firstChildElement(tag); !child.isNull();) {
            const QDomElement next = child.nextSiblingElement(tag);
            menu.removeChild(child);
            child = next;
        }
    }
}

// What the file says about @p appId in the menus of @p path forgotten: its
// <Filename> in their own <Include>s and <Exclude>s (not inside a rule's
// <And> / <Or> / <Not>), and a rule element left empty.
void forgetApp(const MenuDocument &document, const QString &path, const QString &appId)
{
    for (QDomElement menu : document.menus(path)) {
        for (QDomElement rule = menu.firstChildElement(); !rule.isNull();) {
            const QDomElement nextRule = rule.nextSiblingElement();
            if (rule.tagName() == kInclude || rule.tagName() == kExclude) {
                for (QDomElement file = rule.firstChildElement(kFilename); !file.isNull();) {
                    const QDomElement nextFile = file.nextSiblingElement(kFilename);
                    if (file.text().trimmed() == appId) {
                        rule.removeChild(file);
                    }
                    file = nextFile;
                }
                if (rule.firstChildElement().isNull()) {
                    menu.removeChild(rule);
                }
            }
            rule = nextRule;
        }
    }
}

MenuDocument addRule(MenuDocument document, const QString &appId, const QString &path, const QString &tag)
{
    const QString menuPath = MenuDocument::normalizedPath(path);
    forgetApp(document, menuPath, appId);
    QDomElement rule = document.root().ownerDocument().createElement(tag);
    rule.appendChild(textElement(document.root().ownerDocument(), kFilename, appId));
    document.ensureMenu(menuPath).appendChild(rule);
    return document;
}

// The <Move> in the root that put a group at @p path, if AppGrid wrote one.
QDomElement rootMoveTo(const MenuDocument &document, const QString &path)
{
    for (QDomElement move = document.root().firstChildElement(kMove); !move.isNull(); move = move.nextSiblingElement(kMove)) {
        if (MenuDocument::normalizedPath(MenuDocument::childText(move, QStringLiteral("New"))) == path) {
            return move;
        }
    }
    return {};
}
}

namespace MenuEdits
{
MenuDocument copyApp(MenuDocument document, const QString &appId, const QString &to)
{
    return addRule(std::move(document), appId, to, kInclude);
}

MenuDocument removeApp(MenuDocument document, const QString &appId, const QString &from)
{
    return addRule(std::move(document), appId, from, kExclude);
}

MenuDocument moveApp(MenuDocument document, const QString &appId, const QString &from, const QString &to)
{
    return copyApp(removeApp(std::move(document), appId, from), appId, to);
}

MenuDocument reorder(MenuDocument document, const QString &path, const QStringList &order)
{
    const QString menuPath = MenuDocument::normalizedPath(path);
    removeChildren(document.menus(menuPath), kLayout);
    QDomDocument dom = document.root().ownerDocument();
    QDomElement layout = dom.createElement(kLayout);
    const auto merge = [&dom](const QString &type) {
        QDomElement element = dom.createElement(kMerge);
        element.setAttribute(QStringLiteral("type"), type);
        return element;
    };
    bool groups = false;
    bool apps = false;
    for (const QString &entry : order) {
        if (entry.endsWith(QLatin1Char('/'))) {
            if (!groups) {
                groups = true;
                layout.appendChild(merge(QStringLiteral("menus")));
            }
            layout.appendChild(textElement(dom, kMenuname, bare(entry)));
        } else {
            if (!apps) {
                apps = true;
                layout.appendChild(merge(QStringLiteral("files")));
            }
            layout.appendChild(textElement(dom, kFilename, entry));
        }
    }
    // A layout without a <Merge> of a kind hides what it does not list of
    // that kind: groups and apps added later must still show.
    if (!groups) {
        layout.insertBefore(merge(QStringLiteral("menus")), layout.firstChild());
    }
    if (!apps) {
        layout.appendChild(merge(QStringLiteral("files")));
    }
    document.ensureMenu(menuPath).appendChild(layout);
    return document;
}

MenuDocument sortByName(MenuDocument document, const QString &path)
{
    removeChildren(document.menus(MenuDocument::normalizedPath(path)), kLayout);
    return document;
}

QString freeName(const MenuDocument &document, const QString &parent, const QString &wanted, const QSet<QString> &shown)
{
    QString base = wanted.trimmed();
    base.replace(QLatin1Char('/'), QLatin1Char('-'));
    if (base.isEmpty()) {
        base = QStringLiteral("Group");
    }
    const QString parentPath = MenuDocument::normalizedPath(parent);
    const auto taken = [&](const QString &name) {
        return shown.contains(name) || !document.menus(parentPath + name + QLatin1Char('/')).isEmpty();
    };
    QString name = base;
    for (int n = 2; taken(name); ++n) {
        name = base + QLatin1Char('-') + QString::number(n);
    }
    return name;
}

NewGroup createGroup(MenuDocument document, const QString &parent, const QString &name, const QSet<QString> &shown, const QString &directoryFile)
{
    const QString path = MenuDocument::normalizedPath(MenuDocument::normalizedPath(parent) + freeName(document, parent, name, shown));
    QDomElement menu = document.ensureMenu(path);
    menu.appendChild(textElement(document.root().ownerDocument(), QStringLiteral("Directory"), directoryFile));
    return {std::move(document), path};
}

std::optional<NewGroup> moveGroup(MenuDocument document, const QString &from, const QString &into, const QSet<QString> &shown)
{
    const QString fromPath = MenuDocument::normalizedPath(from);
    const QString intoPath = MenuDocument::normalizedPath(into);
    if (fromPath.isEmpty() || intoPath.startsWith(fromPath) || parentOf(fromPath) == intoPath) {
        return std::nullopt;
    }
    QDomElement earlier = rootMoveTo(document, fromPath);
    const QString origin = earlier.isNull() ? QString() : MenuDocument::normalizedPath(MenuDocument::childText(earlier, QStringLiteral("Old")));
    // Back where it started: its own name, which what the file says about
    // it there would otherwise count as taken.
    const bool goingBack = !origin.isEmpty() && parentOf(origin) == intoPath && !shown.contains(lastName(origin));
    const QString name = goingBack ? lastName(origin) : freeName(document, intoPath, lastName(fromPath), shown);
    const QString newPath = intoPath + name + QLatin1Char('/');
    QDomDocument dom = document.root().ownerDocument();

    // Out of its old parent's order.
    for (const QDomElement &parent : document.menus(parentOf(fromPath))) {
        for (QDomElement layout = parent.firstChildElement(kLayout); !layout.isNull(); layout = layout.nextSiblingElement(kLayout)) {
            for (QDomElement entry = layout.firstChildElement(kMenuname); !entry.isNull();) {
                const QDomElement next = entry.nextSiblingElement(kMenuname);
                if (entry.text().trimmed() == lastName(fromPath)) {
                    layout.removeChild(entry);
                }
                entry = next;
            }
        }
    }

    if (earlier.isNull()) {
        // Moved for the first time: what the file says about it at its own
        // path moves along (the spec applies moves after merging).
        QDomElement move = dom.createElement(kMove);
        move.appendChild(textElement(dom, QStringLiteral("Old"), bare(fromPath)));
        move.appendChild(textElement(dom, QStringLiteral("New"), bare(newPath)));
        document.root().appendChild(move);
    } else {
        // Moved before: what the file says about it was written where it
        // was shown, which the rewritten <Move> no longer reaches - it goes
        // to the new place with it.
        QDomElement target = document.ensureMenu(intoPath);
        for (QDomElement menu : document.menus(fromPath)) {
            menu.parentNode().removeChild(menu);
            menu.replaceChild(textElement(dom, kName, name), menu.firstChildElement(kName));
            target.appendChild(menu);
        }
        // A group moved into it after it was moved: that <Move> names a
        // place under where it was, applied after the rewritten one - it
        // follows it (review 2026-12-20, K2: KDE made the old place again).
        for (QDomElement later = earlier.nextSiblingElement(kMove); !later.isNull(); later = later.nextSiblingElement(kMove)) {
            for (const QString &end : {QStringLiteral("Old"), QStringLiteral("New")}) {
                const QString at = MenuDocument::normalizedPath(MenuDocument::childText(later, end));
                if (at.startsWith(fromPath)) {
                    later.replaceChild(textElement(dom, end, bare(newPath + at.mid(fromPath.size()))), later.firstChildElement(end));
                }
            }
        }
        if (origin == newPath) {
            document.root().removeChild(earlier);
        } else {
            earlier.replaceChild(textElement(dom, QStringLiteral("New"), bare(newPath)), earlier.firstChildElement(QStringLiteral("New")));
        }
    }

    // One <NotDeleted/> where it is now (a menu that went along brings its
    // own). No <Deleted/> can be there: freeName() steers clear of one.
    removeChildren(document.menus(newPath), kNotDeleted);
    document.ensureMenu(newPath).appendChild(dom.createElement(kNotDeleted));
    return NewGroup{std::move(document), newPath};
}

MenuDocument setDirectory(MenuDocument document, const QString &path, const QString &directoryFile)
{
    const QString menuPath = MenuDocument::normalizedPath(path);
    removeChildren(document.menus(menuPath), QStringLiteral("Directory"));
    document.ensureMenu(menuPath).appendChild(textElement(document.root().ownerDocument(), QStringLiteral("Directory"), directoryFile));
    return document;
}

MenuDocument deleteGroup(MenuDocument document, const QString &path)
{
    const QString menuPath = MenuDocument::normalizedPath(path);
    if (menuPath.isEmpty()) {
        return document;
    }
    removeChildren(document.menus(menuPath), kDeleted);
    removeChildren(document.menus(menuPath), kNotDeleted);
    document.ensureMenu(menuPath).appendChild(document.root().ownerDocument().createElement(kDeleted));
    return document;
}

MenuDocument restoreDefault(MenuDocument document, const QString &path)
{
    const QString menuPath = MenuDocument::normalizedPath(path);
    if (menuPath.isEmpty()) {
        return document;
    }
    QStringList paths{menuPath};
    for (const auto &move : document.moves()) {
        if (move.to == menuPath) {
            paths << move.from;
        }
    }
    // The apps it took in (its <Include>s, its own groups' too) go back
    // where they came from: their <Exclude>s elsewhere go with it.
    QSet<QString> takenIn;
    const auto collect = [&takenIn](const auto &self, const QDomElement &menu) -> void {
        for (QDomElement child = menu.firstChildElement(); !child.isNull(); child = child.nextSiblingElement()) {
            if (child.tagName() == kInclude) {
                for (QDomElement file = child.firstChildElement(kFilename); !file.isNull(); file = file.nextSiblingElement(kFilename)) {
                    takenIn.insert(file.text().trimmed());
                }
            } else if (child.tagName() == QLatin1String("Menu")) {
                self(self, child);
            }
        }
    };
    for (const QString &each : std::as_const(paths)) {
        for (const QDomElement &menu : document.menus(each)) {
            collect(collect, menu);
            menu.parentNode().removeChild(menu);
        }
    }
    if (!takenIn.isEmpty()) {
        const QDomNodeList excludes = document.root().elementsByTagName(kExclude);
        QList<QDomElement> rules;
        for (int i = 0; i < excludes.count(); ++i) {
            rules << excludes.at(i).toElement();
        }
        for (QDomElement rule : std::as_const(rules)) {
            for (QDomElement file = rule.firstChildElement(kFilename); !file.isNull();) {
                const QDomElement next = file.nextSiblingElement(kFilename);
                if (takenIn.contains(file.text().trimmed())) {
                    rule.removeChild(file);
                }
                file = next;
            }
            if (rule.firstChildElement().isNull()) {
                rule.parentNode().removeChild(rule);
            }
        }
    }
    return document;
}
}
