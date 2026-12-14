/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "qmltypes.h"

#include "abstractgroupedmodel.h"
#include "appfiltermodel.h"
#include "hiddenappsmodel.h"
#include "recentappsmodel.h"

#include <QQmlEngine>

#include <mutex>

// Imperative on purpose: both applet .so files and the daemon carry this, and
// two applets in one plasmashell must be able to register the module twice
// (a declarative module registration aborts on the second). The classes'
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
    });
}
