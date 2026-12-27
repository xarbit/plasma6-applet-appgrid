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

install(FILES ${APPGRID_METAINFO_FILE}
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
# (2.0): Plasma runs every shell update script it finds in a data directory
# once - but never one under the user's own (~/.local/share:
# ScriptEngine::pendingUpdateScripts skips it), and a folder
# plasma/shells/org.kde.plasma.desktop there hid the desktop shell's own
# package from Plasma: plasmashell loaded no desktop (scripts/qa/universal.sh,
# 2026-12-23). The universal package puts it in a data directory of its own,
# ~/.local/lib/appgrid/data, which its session environment script adds at
# the end of XDG_DATA_DIRS (packaging/universal/install.py): the system's
# shell is found first, and the script runs as a package's does.
if(APPGRID_UNIVERSAL_BUILD)
    set(APPGRID_UPDATES_DIR lib/appgrid/data)
else()
    set(APPGRID_UPDATES_DIR ${KDE_INSTALL_DATADIR})
endif()
install(FILES package/updates/dev.xarbit.appgrid-launcher-plugin-id.js
        DESTINATION ${APPGRID_UPDATES_DIR}/plasma/shells/org.kde.plasma.desktop/contents/updates)
# The swipe-back hint's arrow, and its mirror for right-to-left layouts: theme
# icons, so -symbolic recolours them.
install(FILES icons/dev.xarbit.appgrid.swipe-back-symbolic.svg icons/dev.xarbit.appgrid.swipe-back-rtl-symbolic.svg
        DESTINATION ${KDE_INSTALL_ICONDIR}/hicolor/scalable/actions)

# Global launcher shortcut, plasmoid-independent (#195): kglobalacceld reads this
# at session start so "Open AppGrid" / "Open in Compact Mode" appear in System
# Settings → Shortcuts and work without the applet on a panel — KRunner's model.
# Installed under a DISTINCT component id (…​.launcher) so it does not merge into
# the plasmoid applet's own component (dev.xarbit.appgrid, which Plasma files
# under "System Services"); a separate Type=Application component lands the
# launcher shortcut under "Applications", beside KRunner.
install(FILES ${APPGRID_KGLOBALACCEL_FILE}
        DESTINATION ${KDE_INSTALL_DATAROOTDIR}/kglobalaccel
        RENAME dev.xarbit.appgrid.launcher.desktop)

# Pre-warm the launcher daemon at login (KRunner's "warm at login" behaviour)
# where it is wanted: `appgrid --at-login` reads the setting daemonAtLogin
# (LoginStart) - by default only where a Launcher widget is set up - and
# starts the daemon resident without a window, so the first open is instant,
# or leaves. Users also toggle the entry in System Settings → Autostart. An
# XDG autostart entry (not a systemd target hook) so it also covers the
# universal build. Where the activation units are installed the daemon starts
# through them, in appgrid.service like every other start - in the session's
# slice, keeping its share of the CPU under load. Without them (universal)
# the process becomes the daemon.
# Made and translated in AppGridTranslatedFiles.cmake.
install(FILES ${APPGRID_AUTOSTART_FILE}
        DESTINATION ${KDE_INSTALL_AUTOSTARTDIR})
