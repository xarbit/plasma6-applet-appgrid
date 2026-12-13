/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    IconName::safe: an icon is a name or a local path; a URL is dropped for
    the fallback icon, never fetched (Kirigami.Icon fetches what it is given).
*/

#include "iconname.h"

#include <QTest>

class TestIconName : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void keepsNamesAndPathsDropsUrls()
    {
        QCOMPARE(IconName::safe(QStringLiteral("org.kde.kate")), QStringLiteral("org.kde.kate"));
        QCOMPARE(IconName::safe(QStringLiteral("/usr/share/pixmaps/x.png")), QStringLiteral("/usr/share/pixmaps/x.png"));
        QCOMPARE(IconName::safe(QStringLiteral("file:///usr/share/pixmaps/x.png")), QStringLiteral("file:///usr/share/pixmaps/x.png"));
        QVERIFY(IconName::safe(QStringLiteral("http://example.org/x.png")).isEmpty());
        QVERIFY(IconName::safe(QStringLiteral("https://example.org/x.png")).isEmpty());
    }
};

QTEST_GUILESS_MAIN(TestIconName)
#include "test_iconname.moc"
