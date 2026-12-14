/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    InstallSource::detect: where an app came from, from its exec line, its
    installed path and the keys Flatpak and snapd write into it.
*/

#include "installsource.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QTest>

using InstallSource::detect;

class TestInstallSource : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    // The keys are the list js/installsource.js is tested against too
    // (review 2026-12-14, A5-DS).
    void theKeysAreTheSharedList()
    {
        QFile file(QStringLiteral(APPGRID_SOURCE_DIR "/tests/qml/installsource_keys.js"));
        QVERIFY(file.open(QIODevice::ReadOnly));
        const QByteArray text = file.readAll();
        const QJsonArray shared = QJsonDocument::fromJson(text.mid(text.indexOf("var keys = [") + 11)).array();
        QStringList keys;
        for (const QJsonValue &key : shared) {
            keys.append(key.toString());
        }
        QCOMPARE(InstallSource::keys(), keys);
    }

    void flatpak()
    {
        QCOMPARE(detect(QStringLiteral("/usr/bin/flatpak run org.gnome.Gedit"), QStringLiteral("/usr/share/applications/gedit.desktop")),
                 QStringLiteral("Flatpak"));
        QCOMPARE(detect(QStringLiteral("gedit"), QStringLiteral("/var/lib/flatpak/exports/share/applications/gedit.desktop")), QStringLiteral("Flatpak"));
        QCOMPARE(detect(QStringLiteral("gedit"), QStringLiteral("/home/u/.local/share/flatpak/exports/share/applications/gedit.desktop")),
                 QStringLiteral("Flatpak"));
        // A distro package that ships upstream's .desktop file, X-Flatpak key
        // and all (Podman Desktop), is a system app.
        QCOMPARE(detect(QStringLiteral("podman-desktop %U"), QStringLiteral("/usr/share/applications/io.podman_desktop.PodmanDesktop.desktop")),
                 QStringLiteral("System"));
    }

    void snap()
    {
        QCOMPARE(detect(QStringLiteral("/snap/code/123/bin/code"), QStringLiteral("/usr/share/applications/code.desktop")), QStringLiteral("Snap"));
        QCOMPARE(detect(QStringLiteral("code"), QStringLiteral("/var/lib/snapd/desktop/applications/code_code.desktop")), QStringLiteral("Snap"));
        QCOMPARE(detect(QStringLiteral("code"), QStringLiteral("/somewhere/code.desktop"), QStringLiteral("code")), QStringLiteral("Snap"));
    }

    // A name that only contains "snap" or "flatpak" is not a sandboxed app.
    void namesAreNotSources()
    {
        QCOMPARE(detect(QStringLiteral("snapper-gui"), QStringLiteral("/usr/share/applications/snapper-gui.desktop")), QStringLiteral("System"));
        QCOMPARE(detect(QStringLiteral("snapshot"), QStringLiteral("/usr/share/applications/org.gnome.Snapshot.desktop")), QStringLiteral("System"));
        QCOMPARE(detect(QStringLiteral("flatpak-builder-gui"), QStringLiteral("/usr/share/applications/flatpak-builder-gui.desktop")),
                 QStringLiteral("System"));
    }

    void appImage()
    {
        QCOMPARE(detect(QStringLiteral("/home/u/Apps/Foo.AppImage"), {}), QStringLiteral("AppImage"));
        QCOMPARE(detect(QStringLiteral("/home/u/Apps/foo.appimage"), {}), QStringLiteral("AppImage"));
        // Quoted, with arguments, behind env (A4-MI).
        QCOMPARE(detect(QStringLiteral("env X=1 \"/home/u/Apps/Foo.AppImage\" %U"), {}), QStringLiteral("AppImage"));
        // A quoted path with a space is one argument (review 2026-12-14, A8-DS).
        QCOMPARE(detect(QStringLiteral("\"/home/u/My Apps/Foo.AppImage\" %U"), {}), QStringLiteral("AppImage"));
        // AppImageLauncher itself is a system app: "appimage" in its name is
        // not a .AppImage file.
        QCOMPARE(detect(QStringLiteral("/usr/bin/appimagelauncherd"), QStringLiteral("/usr/share/applications/appimagelauncherd.desktop")),
                 QStringLiteral("System"));
    }

    void webApp()
    {
        QCOMPARE(detect(QStringLiteral("/usr/bin/chromium --app=https://example.com"), {}), QStringLiteral("Web App"));
        QCOMPARE(detect(QStringLiteral("/usr/bin/vivaldi --app-id=abc"), {}), QStringLiteral("Web App"));
        // A web app in a Flatpak browser is still a web app.
        QCOMPARE(detect(QStringLiteral("flatpak run org.chromium.Chromium --app=https://x"),
                        QStringLiteral("/var/lib/flatpak/exports/share/applications/foo.desktop"),
                        QStringLiteral("org.chromium.Chromium")),
                 QStringLiteral("Web App"));
    }

    void system()
    {
        QCOMPARE(detect(QStringLiteral("/usr/bin/kate"), QStringLiteral("/usr/share/applications/org.kde.kate.desktop")), QStringLiteral("System"));
        QVERIFY(InstallSource::of(KService::Ptr()).isEmpty());
    }
};

QTEST_GUILESS_MAIN(TestInstallSource)

#include "test_installsource.moc"
