# SPDX-FileCopyrightText: 2026 AppGrid Contributors
# SPDX-License-Identifier: GPL-2.0-or-later
#
# What is installed besides the targets: translations, metadata, icons, the shortcut and the autostart entry.
# Included from the top CMakeLists.txt, in its scope: its variables and
# functions are this file's, and CMAKE_CURRENT_SOURCE_DIR is the project's
# root (review 2026-12-14 second round, R4-DS (G): one 729-line file).

# --- Common ---

ki18n_install(po)
ecm_qt_install_logging_categories(EXPORT APPGRID FILE appgrid.categories DESTINATION ${KDE_INSTALL_LOGGINGCATEGORIESDIR})

install(FILES dev.xarbit.appgrid.metainfo.xml
        DESTINATION ${KDE_INSTALL_METAINFODIR})

install(FILES dev.xarbit.appgrid.svg
        DESTINATION ${KDE_INSTALL_ICONDIR}/hicolor/scalable/apps)
# The widgets' pictures in Plasma's widget explorer: a sketch of each, as
# Breeze draws Kickoff's and Kicker's, not the app icon. Only the explorer
# (and the widget's settings window) shows them: the panel button keeps the
# configured icon.
install(FILES icons/dev.xarbit.appgrid.launcher.svg icons/dev.xarbit.appgrid.panel.svg
        DESTINATION ${KDE_INSTALL_ICONDIR}/hicolor/scalable/apps)
# Moves the widgets of the centred launcher's old plugin id to the new one
# (2.0): Plasma runs every shell update script it finds once, from any data
# directory - the universal package's ~/.local/share too.
install(FILES package/updates/dev.xarbit.appgrid-launcher-plugin-id.js
        DESTINATION ${KDE_INSTALL_DATADIR}/plasma/shells/org.kde.plasma.desktop/contents/updates)
# The swipe-back hint's arrow: a theme icon, so -symbolic recolours it.
install(FILES icons/dev.xarbit.appgrid.swipe-back-symbolic.svg
        DESTINATION ${KDE_INSTALL_ICONDIR}/hicolor/scalable/actions)

# Global launcher shortcut, plasmoid-independent (#195): kglobalacceld reads this
# at session start so "Open AppGrid" / "Open in Compact Mode" appear in System
# Settings → Shortcuts and work without the applet on a panel — KRunner's model.
# Installed under a DISTINCT component id (…​.launcher) so it does not merge into
# the plasmoid applet's own component (dev.xarbit.appgrid, which Plasma files
# under "System Services"); a separate Type=Application component lands the
# launcher shortcut under "Applications", beside KRunner.
install(FILES dev.xarbit.appgrid.kglobalaccel.desktop
        DESTINATION ${KDE_INSTALL_DATAROOTDIR}/kglobalaccel
        RENAME dev.xarbit.appgrid.launcher.desktop)

# Pre-warm the launcher daemon at login (KRunner's "warm at login" behaviour):
# `appgrid --daemon` starts resident without a window, so the first open is
# instant instead of a cold start. Shipped enabled; users toggle it in System
# Settings → Autostart. An XDG autostart entry (not a systemd target hook) so it
# also covers the universal build, where D-Bus activation is compiled out.
# Where the activation units are installed it starts the daemon through them,
# with a D-Bus call to its name (dbus-send, part of D-Bus itself), so it runs in
# appgrid.service like every other start - in the session's slice, keeping its
# share of the CPU under load. Without them (universal) it starts the binary.
if(APPGRID_DBUS_ACTIVATION)
    set(APPGRID_AUTOSTART_EXEC "dbus-send --session --print-reply --dest=${APPGRID_APP_ID} /Standalone org.freedesktop.DBus.Peer.Ping")
else()
    set(APPGRID_AUTOSTART_EXEC "appgrid --daemon")
endif()
configure_file(${CMAKE_CURRENT_SOURCE_DIR}/dev.xarbit.appgrid.autostart.desktop.in
               ${CMAKE_BINARY_DIR}/dev.xarbit.appgrid.autostart.desktop @ONLY)
install(FILES ${CMAKE_BINARY_DIR}/dev.xarbit.appgrid.autostart.desktop
        DESTINATION ${KDE_INSTALL_AUTOSTARTDIR})
