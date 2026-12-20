/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    "Manage in Discover" resolves the AppStream id without blocking the GUI
    thread: the call returns at once, the answer comes later, and not at all
    once the asking object is gone.
*/

#include "system/appstreamresolver.h"

#include <KService>

#include <QFile>
#include <QTemporaryDir>
#include <QTest>

class TestAppStreamResolver : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void answersLaterNotInTheCall()
    {
        QObject context;
        bool answered = false;
        QString id = QStringLiteral("unset");
        AppStreamResolver::resolveAsync(QStringLiteral("appgrid-test-no-such-app.desktop"), &context, [&](const QString &result) {
            answered = true;
            id = result;
        });
        QVERIFY2(!answered, "the pool must not load inside the call");
        QTRY_VERIFY_WITH_TIMEOUT(answered, 60000);
        QVERIFY(id.isEmpty()); // no component for an unknown id
    }

    // Two quick asks share one load: each loaded its own pool - a few
    // hundred MB while AppStream rebuilds its cache - and two clicks on
    // "Manage in Discover" loaded two (review 2026-12-15, A10-SO (b)).
    void twoAsksShareOneLoad()
    {
        QObject context;
        int answers = 0;
        const auto count = [&](const QString &) {
            ++answers;
        };
        AppStreamResolver::resolveAsync(QStringLiteral("appgrid-test-a.desktop"), &context, count);
        AppStreamResolver::resolveAsync(QStringLiteral("appgrid-test-b.desktop"), &context, count);
        QCOMPARE(AppStreamResolver::poolsAlive(), 1);
        QTRY_COMPARE_WITH_TIMEOUT(answers, 2, 60000);
        QTRY_COMPARE(AppStreamResolver::poolsAlive(), 0);
    }

    // An app that names its AppStream component says so in its .desktop
    // file: read from KService, which has the entry's keys already - not a
    // second parse of the file (review 2026-12-15, D5-SO).
    void aDeclaredComponentIsReadFromTheService()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("appgrid-test.desktop"));
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("[Desktop Entry]\nType=Application\nName=Test\nExec=true\nX-AppStream-Component=org.example.Test\n");
        file.close();
        QCOMPARE(AppStreamResolver::declaredComponent(KService(path)), QStringLiteral("org.example.Test"));
        QFile plain(dir.filePath(QStringLiteral("plain.desktop")));
        QVERIFY(plain.open(QIODevice::WriteOnly));
        plain.write("[Desktop Entry]\nType=Application\nName=Plain\nExec=true\n");
        plain.close();
        QVERIFY(AppStreamResolver::declaredComponent(KService(plain.fileName())).isEmpty());
    }

    void noAnswerOnceTheContextIsGone()
    {
        bool answered = false;
        {
            QObject context;
            AppStreamResolver::resolveAsync(QStringLiteral("appgrid-test-no-such-app.desktop"), &context, [&](const QString &) {
                answered = true;
            });
        }
        // Until the load is over - it answers before its pool goes - not a
        // fixed wait a cold load outlasts (review 2026-12-15, A9-SO).
        QVERIFY(AppStreamResolver::poolsAlive() > 0);
        QTRY_COMPARE_WITH_TIMEOUT(AppStreamResolver::poolsAlive(), 0, 60000);
        QVERIFY(!answered);
    }
};

QTEST_GUILESS_MAIN(TestAppStreamResolver)

#include "test_appstreamresolver.moc"
