/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include <sessionmanagement.h>

#include <QObject>
#include <QStringList>
#include <QVariantMap>
#include <QtQmlIntegration/qqmlintegration.h>

/**
 * Plasma's session and power actions - sleep, hibernate, restart, shut down,
 * lock, log out, switch user - from LibKWorkspace's SessionManagement, the
 * installed library Plasma's private sessions QML module wraps. A QML type
 * of AppGrid's own, so the launcher imports no private Plasma module for
 * them.
 *
 * Keyed by the header actions' ids ("sleep", "restart", ...): which can run
 * now (availability) and running one (run). Which id is which capability
 * and which call is decided here, once - the header and its settings page
 * each had the table.
 */
class SessionControl : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    /** id → whether it can run now, for every session action. */
    Q_PROPERTY(QVariantMap availability READ availability NOTIFY availabilityChanged)

public:
    explicit SessionControl(QObject *parent = nullptr);

    /** The session actions' ids, in the header's order. */
    [[nodiscard]] static QStringList actionIds();

    [[nodiscard]] QVariantMap availability() const;
    /** Run the session action @p id; false, and nothing runs, when @p id
     *  is none (the header's own actions: settings, the update check). */
    Q_INVOKABLE bool run(const QString &id);

Q_SIGNALS:
    void availabilityChanged();

private:
    SessionManagement m_session;
};

/**
 * Opens the menu editor (kmenuedit), as Kickoff's "Edit Applications…" does:
 * at the menu's root, or at an app or folder. Its own small type, so the
 * centre widget can offer it without building the launcher's controller in
 * plasmashell.
 */
class MenuEditor : public QObject
{
    Q_OBJECT
    QML_ELEMENT

public:
    using QObject::QObject;

    /** Open the editor at @p item - an app's storage id or a menu folder's
     *  path - or, empty, at the root. */
    Q_INVOKABLE void open(const QString &item = QString()) const;

    /** kmenuedit's arguments for @p item. */
    [[nodiscard]] static QStringList arguments(const QString &item);
};
