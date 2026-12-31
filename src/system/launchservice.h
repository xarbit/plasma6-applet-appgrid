/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#pragma once

#include "apps/appresolver.h"

#include <QObject>
#include <QVariantList>

#include <functional>

/**
 * @brief The one place the launcher starts what the user picked.
 *
 * Takes any id the views hold (see AppResolver: an app, a jump-list action or
 * a document) and starts it through AppLauncher. Every app launch is handled
 * the same way, wherever it came from (grid, search, favourites, folders,
 * context menu): it is reported to KActivities, so other launchers and
 * KRunner count it - and so do AppGrid's own recents and Most Used (#242).
 */
class LaunchService : public QObject
{
    Q_OBJECT

public:
    /** What starts a resolved target and tells the system: @p key is its
     *  launchKey(), empty for a document. */
    using Starter = std::function<void(const AppResolver::Target &target, const QString &key)>;

    /** Starts through AppLauncher and reports the launch to KActivities. */
    /** How a resolved target starts: the one rule (#243). A .desktop file
     *  document runs only as KIO runs an application - checked and, if
     *  untrusted, asked - and a trusted link opens its URL; any other
     *  .desktop file opens as text (KIO's OpenUrlJob would follow a link
     *  whatever its options). Any other document opens as Kickoff opens
     *  one: an executable asks whether to run it. */
    enum class How {
        Service,
        Action,
        RunDesktopFile,
        OpenLink,
        OpenDocument,
        OpenAsText,
    };
    [[nodiscard]] static How howToStart(const AppResolver::Target &target);

    explicit LaunchService(QObject *parent = nullptr);
    /** Starts through @p starter: the tests' seam, so the bookkeeping is
     *  checked without starting anything (review 2026-12-15, C5-SO). */
    explicit LaunchService(Starter starter, QObject *parent = nullptr);

    /** Start @p id. Returns false when it resolves to nothing launchable. */
    Q_INVOKABLE bool launch(const QString &id);
    /** Start the jump-list action @p actionName (KServiceAction::name()) of
     *  @p storageId. By name, not index: appActions() skips unlabelled ones. */
    Q_INVOKABLE bool launchAction(const QString &storageId, const QString &actionName);

    /** The labelled jump-list actions of @p storageId as {text, icon, name}. */
    [[nodiscard]] Q_INVOKABLE QVariantList appActions(const QString &storageId) const;
    /** The applications a file favourite @p id can be opened with, as
     *  Kicker's file menu lists them (KApplicationTrader by its MIME type,
     *  the preferred first): [{name, icon, entryPath}]. Empty for anything
     *  not a file - an app, a web link, a .desktop file (#243). Reads
     *  nothing: the type is KIO's, learnt off the GUI thread, else the
     *  name's. */
    [[nodiscard]] Q_INVOKABLE QVariantList openWithFor(const QString &id) const;
    /** Whether favourite @p id is a file or a folder - not an app, a web
     *  link or a .desktop file: what has "Open With" and "Properties". (A
     *  folder too, which Kickoff's menu leaves out: opened with a file
     *  manager, a terminal or an editor.) */
    [[nodiscard]] Q_INVOKABLE bool isFile(const QString &id) const;
    /** Whether @p id is a .desktop file outside the menu, on this machine -
     *  an app by its path, or a link: no menu entry to edit, its file's
     *  properties instead. */
    [[nodiscard]] Q_INVOKABLE bool isAppFile(const QString &id) const;
    /** Open the file favourite @p id with the application @p entryPath
     *  (one openWithFor() listed), through KIO. */
    Q_INVOKABLE void openWith(const QString &entryPath, const QString &id);
    /** KDE's properties dialog for the file favourite @p id. */
    Q_INVOKABLE void showProperties(const QString &id);

    /** The key a launch of @p target is recorded under: the storage id of
     *  the app that started, with "?action=<name>" for a jump-list action.
     *  Not the id it was asked for: "preferred://browser" counts as the
     *  browser it started, and an action that is gone left the app to
     *  start. A .desktop file the menu does not list, run as an
     *  application, by KService's storage id of it (its path), as Kicker
     *  and Kickoff record it. Empty for a document. */
    [[nodiscard]] static QString launchKey(const AppResolver::Target &target);

    /** Tell KActivities of each launch (on by default), as Kicker and
     *  Kickoff do; off with the usage history (General - Features): the
     *  starter then gets no key to report. */
    void setReportsUse(bool reports);
    [[nodiscard]] bool reportsUse() const
    {
        return m_reportsUse;
    }

Q_SIGNALS:
    /** An app was started (by launch() or launchAction()): its storage id,
     *  whether or not KActivities is told (setReportsUse). */
    void appLaunched(const QString &storageId);

private:
    Starter m_starter;
    bool m_reportsUse = true;
};
