/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "launchstatestore.h"
#include "qmltypes.h"
#include "systemactions.h"

#include <KLocalizedQmlContext>
#include <KLocalizedString>
#include <KSharedConfig>

#include <QQmlContext>
#include <QQmlEngine>

#include <QApplication>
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
        // i18n() and friends, as plasmashell and the daemon give them - in
        // English whatever the system's language, so the tests that compare
        // a text compare the source string (on a German desktop they read
        // the installed translation and failed; review 2026-12-13 E1).
        KLocalizedString::setLanguages({QStringLiteral("en_US")});
        KLocalization::setupLocalizedContext(engine);
        engine->rootContext()->setContextProperty(QStringLiteral("realSystemActions"), new SystemActions(engine));
        // A real launch state store, in memory (an empty name with SimpleConfig
        // writes no file).
        engine->rootContext()->setContextProperty(QStringLiteral("memoryLaunchState"),
                                                  new LaunchStateStore(KSharedConfig::openConfig(QString(), KConfig::SimpleConfig), {}, engine));
    }
};

// A QApplication, as plasmashell and the daemon: the native menus
// (PlasmaExtras.Menu, #209) are QMenus.
int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    Setup setup;
    return quick_test_main_with_setup(argc, argv, "appgrid_qml", QUICK_TEST_SOURCE_DIR, &setup);
}

#include "main.moc"
