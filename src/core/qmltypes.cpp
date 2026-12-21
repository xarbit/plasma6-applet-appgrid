/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "core/qmltypes.h"

#include "apps/abstractgroupedmodel.h"
#include "apps/appfiltermodel.h"
#include "apps/hiddenappsmodel.h"
#include "search/searchselection.h"
#include "system/plasmaactions.h"
#include "ui/iconshadow.h"
#include "usage/recentappsmodel.h"

#include <QQmlEngine>

#include <mutex>

// Imperative, once per process: every applet calls this when it starts, and
// both variants share the one core library, so the second call is a no-op.
// (When the core was linked statically into each applet, a declarative module
// registration aborted plasmashell on the second applet.) The classes'
// QML_ELEMENT declarations only describe them to qmllint.
void AppGridQml::registerTypes()
{
    static std::once_flag once;
    std::call_once(once, [] {
        const char *uri = "dev.xarbit.appgrid.models";
        const QString reason = QStringLiteral("Owned by the launcher controller");
        qmlRegisterUncreatableType<AppFilterModel>(uri, 1, 0, "AppFilterModel", reason);
        qmlRegisterUncreatableType<AbstractGroupedModel>(uri, 1, 0, "AbstractGroupedModel", reason);
        qmlRegisterType<HiddenAppsModel>(uri, 1, 0, "HiddenAppsModel");
        qmlRegisterType<RecentAppsModel>(uri, 1, 0, "RecentAppsModel");
        qmlRegisterType<SearchSelection>(uri, 1, 0, "SearchSelection");
        qmlRegisterType<IconShadow>(uri, 1, 0, "IconShadow");
        qmlRegisterType<SessionControl>(uri, 1, 0, "SessionControl");
        qmlRegisterType<MenuEditor>(uri, 1, 0, "MenuEditor");
    });
}
