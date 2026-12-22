/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    The settings process, one at a time: a second launch hands the widget it
    is for, and its window activation, to the one that runs. On a private bus
    (run-with-activities.sh).
*/

#include "standalone/settingsprocess.h"
#include "standalone/settingswindow.h"

#include <QSignalSpy>
#include <QStandardPaths>
#include <QTest>
#include <QWindow>

class TestSettingsProcess : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void aSecondLaunchHandsOver()
    {
        SettingsProcess first;
        QVERIFY(first.claim());
        QSignalSpy shown(&first, &SettingsProcess::showRequested);
        qputenv("XDG_ACTIVATION_TOKEN", "token-1");
        QVERIFY(SettingsProcess::handOver(QStringLiteral("42")));
        QTRY_COMPARE(shown.count(), 1);
        QCOMPARE(shown.at(0).at(0).toString(), QStringLiteral("42"));
        QCOMPARE(shown.at(0).at(1).toString(), QStringLiteral("token-1"));
        // Taken, not passed on to what this process starts.
        QVERIFY(qEnvironmentVariableIsEmpty("XDG_ACTIVATION_TOKEN"));

        // Closing, it lets the name go: the next launch runs on its own.
        first.release();
        qputenv("XDG_ACTIVATION_TOKEN", "token-2");
        QTRY_VERIFY(!SettingsProcess::handOver(QStringLiteral("43")));
        QCOMPARE(shown.count(), 1);
        // Not handed over, kept: the window this process shows takes it
        // (review 2026-12-22, D3).
        QCOMPARE(qEnvironmentVariable("XDG_ACTIVATION_TOKEN"), QStringLiteral("token-2"));
        qunsetenv("XDG_ACTIVATION_TOKEN");
    }

    // The size it was closed at comes back the next time (KWindowConfig).
    void theWindowKeepsItsSize()
    {
        QStandardPaths::setTestModeEnabled(true);
        QWindow closed;
        closed.resize(1111, 777);
        SettingsWindow::saveSize(&closed);
        QWindow next;
        next.resize(400, 300);
        SettingsWindow::restoreSize(&next);
        QCOMPARE(next.size(), QSize(1111, 777));
    }
};

QTEST_MAIN(TestSettingsProcess)
#include "test_settingsprocess.moc"
