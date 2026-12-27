/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    SessionControl and MenuEditor, the QML types that took over from Plasma's
    private sessions and kicker modules: QML can make both, the session
    actions are the header's ids and nothing else runs through them, and the
    menu editor opens at the root or at the item asked for. Which capability
    each id reads and which call it runs is checked against a session that
    answers each capability apart and writes down each call: on a usual
    system SessionManagement answers the same for all, so a mix-up would pass
    unseen there.
*/

#include <QQmlComponent>
#include <QQmlEngine>
#include <QTest>

#include <memory>

#include "core/qmltypes.h"
#include "system/plasmaactions.h"
#include "system/sessionactions.h"

namespace
{
// Every capability its own answer, every call written down by name.
struct FakeSession {
    // clang-format off
    bool canSuspend() const { return asked("suspend"); }
    bool canHibernate() const { return asked("hibernate"); }
    bool canReboot() const { return asked("reboot"); }
    bool canShutdown() const { return asked("shutdown"); }
    bool canLock() const { return asked("lock"); }
    bool canLogout() const { return asked("logout"); }
    bool canSwitchUser() const { return asked("switchUser"); }
    void suspend() { calls.append(QStringLiteral("suspend")); }
    void hibernate() { calls.append(QStringLiteral("hibernate")); }
    void requestReboot() { calls.append(QStringLiteral("requestReboot")); }
    void requestShutdown() { calls.append(QStringLiteral("requestShutdown")); }
    void lock() { calls.append(QStringLiteral("lock")); }
    void requestLogout() { calls.append(QStringLiteral("requestLogout")); }
    void switchUser() { calls.append(QStringLiteral("switchUser")); }
    // clang-format on
    bool asked(const char *what) const
    {
        lastAsked = QLatin1String(what);
        return true;
    }
    mutable QString lastAsked;
    QStringList calls;
};
}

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

    // Each id reads its own capability and runs its own call.
    void eachIdReadsAndRunsItsOwnCall()
    {
        const QHash<QString, QPair<QString, QString>> expected{
            {QStringLiteral("sleep"), {QStringLiteral("suspend"), QStringLiteral("suspend")}},
            {QStringLiteral("hibernate"), {QStringLiteral("hibernate"), QStringLiteral("hibernate")}},
            {QStringLiteral("restart"), {QStringLiteral("reboot"), QStringLiteral("requestReboot")}},
            {QStringLiteral("shutdown"), {QStringLiteral("shutdown"), QStringLiteral("requestShutdown")}},
            {QStringLiteral("lock"), {QStringLiteral("lock"), QStringLiteral("lock")}},
            {QStringLiteral("logout"), {QStringLiteral("logout"), QStringLiteral("requestLogout")}},
            {QStringLiteral("switchuser"), {QStringLiteral("switchUser"), QStringLiteral("switchUser")}},
        };
        const auto &actions = AppGrid::sessionActions<FakeSession>();
        QCOMPARE(qsizetype(actions.size()), expected.size());
        for (const auto &action : actions) {
            const QString id = action.id;
            QVERIFY2(expected.contains(id), qPrintable(id));
            FakeSession session;
            QVERIFY((session.*action.can)());
            QCOMPARE(session.lastAsked, expected.value(id).first);
            action.run(session);
            QCOMPARE(session.calls, QStringList{expected.value(id).second});
        }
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
