/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    BusPresence: who owns a bus name, known without waiting on the bus -
    unknown until the bus answers, then followed as the name comes and goes
    (review 2026-12-14 second round, R1-DS (D)). Runs through
    run-with-activities.sh (private bus).
*/

#include "system/buspresence.h"

#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QElapsedTimer>
#include <QSignalSpy>
#include <QTest>

class TestBusPresence : public QObject
{
    Q_OBJECT

private:
    // A name of this run's own, on a connection of its own, as another
    // process would hold it.
    static QString name(const char *suffix)
    {
        return QStringLiteral("dev.xarbit.appgrid.test%1.p%2").arg(QLatin1String(suffix)).arg(QCoreApplication::applicationPid());
    }

private Q_SLOTS:
    void initTestCase()
    {
        if (!qEnvironmentVariableIsSet("APPGRID_TEST_PRIVATE_BUS")) {
            QSKIP("needs a session bus: run through run-with-activities.sh");
        }
    }

    // Not known at once, and asking does not wait; then absent.
    void anUnownedNameIsAbsentOnceAnswered()
    {
        QElapsedTimer timer;
        timer.start();
        BusPresence presence(name("unowned"));
        QVERIFY(timer.elapsed() < 100);
        QVERIFY(!presence.answered());
        QVERIFY(!presence.present());
        QSignalSpy answered(&presence, &BusPresence::answeredChanged);
        QTRY_VERIFY(presence.answered());
        QCOMPARE(answered.count(), 1);
        QVERIFY(!presence.present());
    }

    // A name already owned: present, with its owner, once answered.
    void anOwnedNameIsPresentWithItsOwner()
    {
        auto other = QDBusConnection::connectToBus(QDBusConnection::SessionBus, QStringLiteral("owner-a"));
        QVERIFY(other.registerService(name("owned")));
        BusPresence presence(name("owned"));
        QTRY_VERIFY(presence.answered());
        QVERIFY(presence.present());
        QCOMPARE(presence.owner(), other.baseService());
        other.unregisterService(name("owned"));
        QDBusConnection::disconnectFromBus(QStringLiteral("owner-a"));
    }

    // Followed as it comes, goes and comes back.
    void theNameIsFollowed()
    {
        BusPresence presence(name("follow"));
        QTRY_VERIFY(presence.answered());
        QSignalSpy owners(&presence, &BusPresence::ownerChanged);
        auto other = QDBusConnection::connectToBus(QDBusConnection::SessionBus, QStringLiteral("owner-b"));
        QVERIFY(other.registerService(name("follow")));
        QTRY_VERIFY(presence.present());
        QCOMPARE(presence.owner(), other.baseService());
        QVERIFY(other.unregisterService(name("follow")));
        QTRY_VERIFY(!presence.present());
        QCOMPARE(owners.count(), 2);
        QCOMPARE(owners.last().at(0).toString(), QString());
        QDBusConnection::disconnectFromBus(QStringLiteral("owner-b"));
    }
};

QTEST_GUILESS_MAIN(TestBusPresence)

#include "test_buspresence.moc"
