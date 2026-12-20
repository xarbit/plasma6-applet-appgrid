/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    SessionControl and MenuEditor, the QML types that took over from Plasma's
    private sessions and kicker modules: QML can make both, the session
    actions are the header's ids and nothing else runs through them, and the
    menu editor opens at the root or at the item asked for. Which capability
    each id reads is not compared with SessionManagement here: on a usual
    system every answer is the same, so a mix-up would pass unseen.
*/

#include <QQmlComponent>
#include <QQmlEngine>
#include <QTest>

#include <memory>

#include "core/qmltypes.h"
#include "system/plasmaactions.h"

class TestPlasmaActions : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    // The launcher's QML imports them from AppGrid's own module.
    void qmlMakesBoth()
    {
        AppGridQml::registerTypes();
        QQmlEngine engine;
        for (const char *type : {"SessionControl", "MenuEditor"}) {
            QQmlComponent component(&engine);
            component.setData(QByteArray("import dev.xarbit.appgrid.models\n") + type + " {}", QUrl());
            const std::unique_ptr<QObject> object(component.create());
            QVERIFY2(object, qPrintable(component.errorString()));
        }
    }

    // One table: the header's session ids, the same keys in the
    // availability, and nothing else run through it.
    void sessionActionsAreTheHeadersIds()
    {
        const QStringList ids{QStringLiteral("sleep"),
                              QStringLiteral("hibernate"),
                              QStringLiteral("restart"),
                              QStringLiteral("shutdown"),
                              QStringLiteral("lock"),
                              QStringLiteral("logout"),
                              QStringLiteral("switchuser")};
        QCOMPARE(SessionControl::actionIds(), ids);
        SessionControl control;
        QStringList keys = control.availability().keys();
        QStringList sorted = ids;
        keys.sort();
        sorted.sort();
        QCOMPARE(keys, sorted);
        QVERIFY(!control.run(QStringLiteral("settings")));
        QVERIFY(!control.run(QStringLiteral("updateCheck")));
        QVERIFY(!control.run(QString()));
    }

    void menuEditorOpensAtTheRootOrTheItem()
    {
        QVERIFY(MenuEditor::arguments(QString()).isEmpty());
        QCOMPARE(MenuEditor::arguments(QStringLiteral("org.kde.kate.desktop")), QStringList{QStringLiteral("org.kde.kate.desktop")});
        QCOMPARE(MenuEditor::arguments(QStringLiteral("Development/")), QStringList{QStringLiteral("Development/")});
    }
};

QTEST_MAIN(TestPlasmaActions)
#include "test_plasmaactions.moc"
