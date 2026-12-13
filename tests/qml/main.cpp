/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "launchstatestore.h"
#include "qmltypes.h"
#include "systemactions.h"

#include <KSharedConfig>

#include <QQmlContext>
#include <QQmlEngine>

#include <QObject>
#include <QtQuickTest>

// The shared QML imports dev.xarbit.appgrid.models for the C++ enums, which
// the applets and the daemon register at startup; do the same here.
class Setup : public QObject
{
    Q_OBJECT

public Q_SLOTS:
    void applicationAvailable()
    {
        AppGridQml::registerTypes();
    }

    // The real directory lister, for the tests that must not stub it (the
    // file browser end to end).
    void qmlEngineAvailable(QQmlEngine *engine)
    {
        engine->rootContext()->setContextProperty(QStringLiteral("realSystemActions"), new SystemActions(engine));
        // A real launch state store, in memory (an empty name with SimpleConfig
        // writes no file).
        engine->rootContext()->setContextProperty(QStringLiteral("memoryLaunchState"),
                                                  new LaunchStateStore(KSharedConfig::openConfig(QString(), KConfig::SimpleConfig), {}, engine));
    }
};

QUICK_TEST_MAIN_WITH_SETUP(appgrid_qml, Setup)

#include "main.moc"
