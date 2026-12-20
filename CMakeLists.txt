# SPDX-FileCopyrightText: 2026 AppGrid Contributors
# SPDX-License-Identifier: GPL-2.0-or-later

# 3.24: the daemon keeps one library with $<LINK_LIBRARY:...> (below); the
# tests set their environment with ENVIRONMENT_MODIFICATION (3.22). Any
# distro with Plasma 6.8 has a newer CMake.
cmake_minimum_required(VERSION 3.24)
project(AppGrid VERSION 2.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# 2.0 targets Plasma 6.8+ (Wayland-only); KF6 6.30 and Qt 6.11 are what
# Plasma 6.8 requires (its PlasmaActivities and KScreenLocker ask for Qt 6.11).
# The 1.9.x maintenance line keeps supporting older Plasma 6 releases.
set(QT_MIN_VERSION 6.11)
set(KF6_MIN_VERSION 6.30)
set(PLASMA_MIN_VERSION 6.8)

# ECM ships KDEInstallDirs, which defines the KDE_INSTALL_* paths this build
# installs into. Include it before find_package(Qt6) — Qt pulls in
# GNUInstallDirs, and if that runs first the KDE_INSTALL_* dirs get shadowed
# by CMAKE_INSTALL_*, which ECM warns about.
# At the frameworks floor: KF6 6.30's own config asks for an ECM as new
# (review 2026-12-13, G15-DS, G12-GLM).
find_package(ECM ${KF6_MIN_VERSION} REQUIRED NO_MODULE)
set(CMAKE_MODULE_PATH ${ECM_MODULE_PATH})

# Test suite off by default so distro/makepkg builds stay lean; the ci/tests
# presets turn it on. Declared before KDECMakeSettings, which pulls in CTest and
# would otherwise default it ON.
option(BUILD_TESTING "Build the test suite" OFF)

include(KDEInstallDirs)
include(KDECMakeSettings)
include(KDECompilerSettings NO_POLICY_SCOPE)
include(FeatureSummary)
include(ECMQtDeclareLoggingCategory)

# Universal-build flag — enables the in-app update checker (notify-only,
# opt-in via config). Distros that ship via their package manager should
# leave this OFF so the package manager remains the source of truth for
# updates. The universal tarball CI job turns it ON.
option(APPGRID_UNIVERSAL_BUILD "Compile in the in-app update checker for universal tarball releases" OFF)

# Install D-Bus + systemd user units so the daemon is started on demand by an
# activating method call (like KRunner's plasma-krunner.service), instead of an
# explicit launch. The plasmoid keeps the explicit-launch path as the fallback
# when this is off.
option(APPGRID_DBUS_ACTIVATION "Install D-Bus/systemd activation units for the daemon" ON)
# The relocatable universal tarball has no fixed install prefix, so the absolute
# Exec paths baked into the activation units would be wrong — keep it explicit.
if(APPGRID_UNIVERSAL_BUILD)
    set(APPGRID_DBUS_ACTIVATION OFF)
endif()

# Compiler warnings. Off by default so distro/makepkg builds stay quiet and a
# new compiler warning can never break a user's build. CI turns this ON to add
# -Wall/-Wextra -Werror, so warnings fail the pipeline instead.
option(APPGRID_STRICT_WARNINGS "Enable -Wall/-Wextra and treat warnings as errors (CI gate)" OFF)

include(cmake/AppGridVersion.cmake)


# Single source for the application id. Feeds both the KDE translation domain
# (so C++ can use plain i18n()) and the AppGrid::ApplicationId constant
# (KActivities agent id) — see src/common/appgridconstants.h.
set(APPGRID_APP_ID "dev.xarbit.appgrid")


find_package(Qt6 ${QT_MIN_VERSION} REQUIRED COMPONENTS Quick Qml Gui DBus Xml)
# Widgets is needed only by the standalone executable: a QApplication gets the
# KDE platform style and palette. The plasmoid runs inside the Plasma shell.
find_package(Qt6 ${QT_MIN_VERSION} REQUIRED COMPONENTS Widgets)
if(APPGRID_UNIVERSAL_BUILD)
    find_package(Qt6 ${QT_MIN_VERSION} REQUIRED COMPONENTS Network)
endif()
find_package(KF6 ${KF6_MIN_VERSION} REQUIRED COMPONENTS
    Config
    CoreAddons
    I18n
    IconThemes
    KIO
    Runner
    Service
    WindowSystem
)
# An API deprecated at or before the floor fails the build instead of a
# review (review 2026-12-13, C9-GLM).
include(ECMDeprecationSettings)
# Plasma and LayerShellQt at their own floor: without it Plasma took the KF
# version (KF's numbering, not Plasma's) and LayerShellQt had none (review
# 2026-12-14, G9-MI).
ecm_set_disabled_deprecation_versions(QT ${QT_MIN_VERSION} KF ${KF6_MIN_VERSION} PLASMA ${PLASMA_MIN_VERSION} LAYERSHELLQTINTERFACE ${PLASMA_MIN_VERSION})
# LayerShellQt is versioned with Plasma.
find_package(LayerShellQt ${PLASMA_MIN_VERSION} REQUIRED)
find_package(Plasma ${PLASMA_MIN_VERSION} REQUIRED)
find_package(PlasmaQuick ${PLASMA_MIN_VERSION} REQUIRED)
# OutputOrderWatcher: the primary screen as Plasma sets it (#236).
find_package(LibKWorkspace ${PLASMA_MIN_VERSION} REQUIRED)
# Write-side: KActivities::ResourceInstance::notifyAccessed broadcasts AppGrid
# launches to the system-wide KActivities database so Kickoff / KRunner / Plasma
# Activities see AppGrid as a contributing launcher.
# Read-side: PlasmaActivitiesStats exposes the frecency-ordered ResultModel that
# powers the opt-in "Bias results by recent usage" search ranking (see
# FrecencyProvider). The grid sort intentionally stays off this — #95 close-out.
find_package(PlasmaActivities ${PLASMA_MIN_VERSION} REQUIRED)
find_package(PlasmaActivitiesStats ${PLASMA_MIN_VERSION} REQUIRED)
# AppStream metadata pool — resolves an app's .desktop id to its canonical
# component id across all backends (distro/PackageKit, Flatpak, Snap) for
# the "Manage in Discover" action. Same resolver Kicker and Discover use.
find_package(AppStreamQt 1.0 REQUIRED)

# What the core's headers show its users (the applets, the daemon, the
# tests): those link it through the core. The rest the core uses inside, and
# links PRIVATE - a user that needs one of them links it itself. Before,
# all of it was PUBLIC, and the daemon carried some 25 libraries it never
# called in its own NEEDED list (namcap; review 2026-12-14 follow-up).
set(APPGRID_CORE_PUBLIC_LIBS
    Qt6::Quick
    Qt6::Gui
    Qt6::DBus
    # The user's menu file (MenuDocument): QDomDocument, as KService reads
    # the menus with it - no library the launcher did not load already.
    Qt6::Xml
    KF6::ConfigCore
    # KConfigSkeleton, the base of the generated AppGridConfig.
    KF6::ConfigGui
    KF6::Service
    KF6::CoreAddons
)
set(APPGRID_COMMON_LIBS
    Plasma::Plasma
    KF6::I18n
    KF6::KIOGui
    # Registers the default KIO job UI delegate factory (launch prompts/errors).
    KF6::KIOWidgets
    KF6::WindowSystem
    KF6::IconThemes
    LayerShellQt::Interface
    Plasma::PlasmaQuick
    PW::KWorkspace
    KF6::Runner
    Plasma::Activities
    Plasma::ActivitiesStats
    AppStreamQt
)


include(cmake/AppGridSources.cmake)

include(cmake/AppGridTranslatedFiles.cmake)
include(cmake/AppGridTargets.cmake)

include(cmake/AppGridInstalls.cmake)

# --- Tests ---

if(BUILD_TESTING)
    enable_testing()
    add_subdirectory(tests)
endif()

feature_summary(WHAT ALL INCLUDE_QUIET_PACKAGES FATAL_ON_MISSING_REQUIRED_PACKAGES)
