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

# Resolved version baked into the binary (update checker + i: view):
#   1. APPGRID_VERSION_OVERRIDE wins (CI injects exact tag here).
#   2. On a release tag → CMAKE_PROJECT_VERSION (clean "2.0.0").
#   3. Local dev → "${BASE}-dev.<N>+self.g<sha>". The +self.g… build-metadata
#      tail flags hand-built binaries vs CI artifacts; semver ignores build
#      metadata for ordering so update behavior matches.
set(APPGRID_VERSION_OVERRIDE "" CACHE STRING
    "Explicit version string to bake into the binary (overrides git-derived)")
if(APPGRID_VERSION_OVERRIDE)
    set(APPGRID_VERSION_STRING "${APPGRID_VERSION_OVERRIDE}")
else()
    set(APPGRID_VERSION_STRING "${CMAKE_PROJECT_VERSION}")
    find_package(Git QUIET)
    if(Git_FOUND AND EXISTS "${CMAKE_SOURCE_DIR}/.git")
        execute_process(
            COMMAND ${GIT_EXECUTABLE} describe --tags --exact-match HEAD
            WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
            OUTPUT_VARIABLE _appgrid_exact_tag
            OUTPUT_STRIP_TRAILING_WHITESPACE
            ERROR_QUIET
            RESULT_VARIABLE _appgrid_on_tag
        )
        # Exactly at a tag of this version: the tag says it, pre-release
        # suffix included (v2.0.0-rc.1 -> 2.0.0-rc.1); the project version
        # alone dropped the -rc (review 2026-12-14, G9-GLM).
        string(REPLACE "." "\\." _appgrid_version_re "${CMAKE_PROJECT_VERSION}")
        if(_appgrid_on_tag EQUAL 0 AND _appgrid_exact_tag MATCHES "^v?(${_appgrid_version_re}(-.+)?)$")
            set(APPGRID_VERSION_STRING "${CMAKE_MATCH_1}")
        endif()
        if(NOT _appgrid_on_tag EQUAL 0)
            execute_process(
                COMMAND ${GIT_EXECUTABLE} describe --tags --abbrev=0
                WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
                OUTPUT_VARIABLE _appgrid_last_tag
                OUTPUT_STRIP_TRAILING_WHITESPACE
                ERROR_QUIET
            )
            if(_appgrid_last_tag)
                execute_process(
                    COMMAND ${GIT_EXECUTABLE} rev-list ${_appgrid_last_tag}..HEAD --count
                    WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
                    OUTPUT_VARIABLE _appgrid_rev_count
                    OUTPUT_STRIP_TRAILING_WHITESPACE
                    ERROR_QUIET
                )
            else()
                execute_process(
                    COMMAND ${GIT_EXECUTABLE} rev-list --count HEAD
                    WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
                    OUTPUT_VARIABLE _appgrid_rev_count
                    OUTPUT_STRIP_TRAILING_WHITESPACE
                    ERROR_QUIET
                )
            endif()
            execute_process(
                COMMAND ${GIT_EXECUTABLE} rev-parse --short=7 HEAD
                WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
                OUTPUT_VARIABLE _appgrid_git_sha
                OUTPUT_STRIP_TRAILING_WHITESPACE
                ERROR_QUIET
            )
            if(_appgrid_rev_count AND _appgrid_git_sha)
                set(APPGRID_VERSION_STRING
                    "${CMAKE_PROJECT_VERSION}-dev.${_appgrid_rev_count}+self.g${_appgrid_git_sha}")
            endif()
        endif()
    endif()
endif()
message(STATUS "AppGrid version string: ${APPGRID_VERSION_STRING}")

# The build's identity: the version, and when it was configured (by
# SOURCE_DATE_EPOCH when the distribution sets it, so a reproducible build
# stays one). The version alone named two builds of one commit alike. The
# daemon reports it over D-Bus; the build installs it as a file, and the
# plasmoid replaces a daemon that differs from what is installed (QA
# 2026-12-14, QA4).
string(TIMESTAMP _appgrid_build_time "%Y%m%dT%H%M%SZ" UTC)
set(APPGRID_BUILD_ID "${APPGRID_VERSION_STRING}@${_appgrid_build_time}")
# Written only when it changed: two sources include it, not every one.
file(CONFIGURE OUTPUT ${CMAKE_BINARY_DIR}/appgridbuildid.h
    CONTENT "// Generated by CMakeLists.txt.\n#pragma once\n#define APPGRID_BUILD_ID \"@APPGRID_BUILD_ID@\"\n" @ONLY)
file(CONFIGURE OUTPUT ${CMAKE_BINARY_DIR}/build-id CONTENT "@APPGRID_BUILD_ID@\n" @ONLY)

# Single source for the application id. Feeds both the KDE translation domain
# (so C++ can use plain i18n()) and the AppGrid::ApplicationId constant
# (KActivities agent id) — see src/appgridconstants.h.
set(APPGRID_APP_ID "dev.xarbit.appgrid")


find_package(Qt6 ${QT_MIN_VERSION} REQUIRED COMPONENTS Quick Qml Gui DBus)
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


# --- Shared C++ sources (both variants) ---
# Everything except the per-variant plugin register (appgridplugin_register.cpp
# for center, appgridpanelplugin.* for panel), which the calls add inline.
set(APPGRID_COMMON_SOURCES
    src/activityscope.cpp
    src/activityscope.h
    src/appactionid.cpp
    src/appgridconfigbase.cpp
    src/appgridconfigbase.h
    src/applauncher.cpp
    src/applauncher.h
    src/appresolver.cpp
    src/appresolver.h
    src/documentinfo.cpp
    src/documentinfo.h
    src/iconname.h
    src/appgridfiles.h
    src/launchservice.cpp
    src/launchservice.h
    src/appactionid.h
    src/appgridcontroller.cpp
    src/appgridcontroller.h
    src/activitynames.cpp
    src/appgridfavoritesmodel.cpp
    src/appgridfavoritesmodel.h
    src/favoriteid.cpp
    src/favoriteid.h
    src/appstreamresolver.cpp
    src/appstreamresolver.h
    src/appmodel.cpp
    src/appmodel.h
    src/appmodelassembly.cpp
    src/appmodelassembly.h
    src/appfields.cpp
    src/appfields.h
    src/appfieldscache.cpp
    src/appidsmodel.cpp
    src/appidsmodel.h
    src/appfieldscache.h
    src/appfiltermodel.cpp
    src/appranking.cpp
    src/appranking.h
    src/appsearch.cpp
    src/appsearch.h
    src/approwindex.cpp
    src/approwindex.h
    src/defaultappsprovider.cpp
    src/defaultappsprovider.h
    src/defaultappsresolver.cpp
    src/defaultappsresolver.h
    src/appfiltermodel.h
    src/categorymapping.cpp
    src/categorymapping.h
    src/categoryqueries.cpp
    src/categoryqueries.h
    src/categoryrowsmodel.cpp
    src/categoryrowsmodel.h
    src/qmltypes.cpp
    src/qmltypes.h
    src/discoverbackends.cpp
    src/discoverbackends.h
    src/hiddenappsmodel.cpp
    src/hiddenappsmodel.h
    src/installsource.cpp
    src/recentappsmodel.cpp
    src/recentappsmodel.h
    src/installsource.h
    src/appletmigration.cpp
    src/appletmigration.h
    src/appurl.h
    src/configcleanup.cpp
    src/configcleanup.h
    src/localsystem.cpp
    src/localsystem.h
    src/runnerresults.cpp
    src/standaloneclient.cpp
    src/standaloneclient.h
    src/runnerresults.h
    src/searchranking.cpp
    src/searchranking.h
    src/launchbookkeeping.cpp
    src/launchbookkeeping.h
    src/favoriteorder.h
    src/launchstatestore.cpp
    src/sharedsettings.cpp
    src/sharedsettings.h
    src/launchstatestore.h
    src/keyvaluelist.h
    src/favoritesfolderlogic.cpp
    src/favoritesfolderlogic.h
    src/abstractgroupedmodel.cpp
    src/abstractgroupedmodel.h
    src/favoritesgroupedmodel.cpp
    src/favoritesgroupedmodel.h
    src/menuscanner.cpp
    src/menuscanner.h
    src/menutree.cpp
    src/menutree.h
    src/menutreemodel.cpp
    src/menutreemodel.h
    src/menutreesource.cpp
    src/menutreesource.h
    src/runnerfiltermodel.cpp
    src/runnerfiltermodel.h
    src/unifiedsearchmodel.cpp
    src/unifiedsearchmodel.h
    src/frecencyprovider.cpp
    src/frecencyprovider.h
    src/kastatsresources.cpp
    src/kastatsresources.h
    src/usedappsprovider.cpp
    src/usedappsprovider.h
    src/newappstracker.cpp
    src/newappstracker.h
    src/windowconfigurator.cpp
    src/windowconfigurator.h
    src/runnerservice.cpp
    src/runnerservice.h
    src/widgetsettings.cpp
    src/widgetsettings.h
    src/searchselection.cpp
    src/searchselection.h
    src/buspresence.cpp
    src/buspresence.h
    src/plasmoidclient.cpp
    src/plasmoidclient.h
    src/plasmoidbus.cpp
    src/plasmoidbus.h
    src/systemactions.cpp
    src/systemactions.h
    src/frecencyscoring.cpp
    src/frecencyscoring.h
)
# D-Bus: the plasmoid and the daemon each export one interface and call the
# other's, both generated from the XML in src/dbus, so the two sides cannot
# drift. The exporters get adaptors, the callers typed proxies.
set(APPGRID_DBUS_PLASMOID_XML ${CMAKE_CURRENT_SOURCE_DIR}/src/dbus/dev.xarbit.appgrid.Plasmoid.xml)
set(APPGRID_DBUS_STANDALONE_XML ${CMAKE_CURRENT_SOURCE_DIR}/src/dbus/dev.xarbit.appgrid.Standalone.xml)
set_source_files_properties(${APPGRID_DBUS_PLASMOID_XML} PROPERTIES CLASSNAME PlasmoidInterface NO_NAMESPACE ON)
set_source_files_properties(${APPGRID_DBUS_STANDALONE_XML} PROPERTIES CLASSNAME StandaloneInterface NO_NAMESPACE ON)
qt_add_dbus_interface(APPGRID_COMMON_SOURCES ${APPGRID_DBUS_PLASMOID_XML} plasmoidinterface)
qt_add_dbus_interface(APPGRID_COMMON_SOURCES ${APPGRID_DBUS_STANDALONE_XML} standaloneinterface)

# Update checker is compiled in only for universal-tarball builds.
if(APPGRID_UNIVERSAL_BUILD)
    list(APPEND APPGRID_COMMON_SOURCES src/updatechecker.cpp src/updatechecker.h)
endif()

# Logging categories, listed for kdebugsettings via the installed .categories.
ecm_qt_declare_logging_category(APPGRID_COMMON_SOURCES
    HEADER appgrid_debug.h
    IDENTIFIER APPGRID
    CATEGORY_NAME dev.xarbit.appgrid
    DEFAULT_SEVERITY Warning
    DESCRIPTION "AppGrid launcher"
    EXPORT APPGRID)
ecm_qt_declare_logging_category(APPGRID_COMMON_SOURCES
    HEADER appgrid_frecency_debug.h
    IDENTIFIER APPGRID_FRECENCY
    CATEGORY_NAME dev.xarbit.appgrid.frecency
    DEFAULT_SEVERITY Warning
    DESCRIPTION "AppGrid launcher (search usage ranking)"
    EXPORT APPGRID)
ecm_qt_declare_logging_category(APPGRID_COMMON_SOURCES
    HEADER appgrid_perf_debug.h
    IDENTIFIER APPGRID_PERF
    CATEGORY_NAME dev.xarbit.appgrid.perf
    DEFAULT_SEVERITY Warning
    DESCRIPTION "AppGrid launcher (timings)"
    EXPORT APPGRID)

# The launcher core, compiled once and linked by both applets, the standalone
# daemon and the tests. Static and position-independent, so it can go into
# the applet plugins.
# The launcher's settings class (AppGridConfig on appgridrc), generated from
# the applet's config/main.xml so the two never drift: identical entries, only
# the backing file differs. In the core: the daemon and the panel applet (which
# shares the daemon's settings, Z2) both use it.
set(_appgrid_kcfg ${CMAKE_BINARY_DIR}/appgridconfig.kcfg)
file(READ ${CMAKE_CURRENT_SOURCE_DIR}/package/contents/config/main.xml _appgrid_main_xml)
string(REPLACE "<kcfgfile name=\"\"/>" "<kcfgfile name=\"appgridrc\"/>" _appgrid_main_xml "${_appgrid_main_xml}")
file(WRITE ${_appgrid_kcfg} "${_appgrid_main_xml}")
# Editing main.xml (a new settings key) re-runs the configure step that
# writes the .kcfg from it (review 2026-12-13, G16-DS).
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/package/contents/config/main.xml)
# The .kcfgc's File= points at this generated .kcfg (resolved against the .kcfgc
# location); copy it next to the generated schema so kconfig_add_kcfg_files
# finds both in the build dir.
configure_file(${CMAKE_CURRENT_SOURCE_DIR}/src/standalone/appgridconfig.kcfgc
               ${CMAKE_BINARY_DIR}/appgridconfig.kcfgc COPYONLY)

# Everything that goes into the applet .so files and the core library must be
# PIC, including object libraries that do not inherit a target's property.
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
# One shared core for both applets and the daemon. Linked statically, each
# applet .so carried its own copy, and plasmashell (which loads both) held
# every piece of process-wide state twice: two lists of the widgets on the
# bus (switching a widget's variant gave the bus name up under the new one),
# two registrations of the QML types. A private library: no headers, no
# version links, in a directory of its own, found through the RPATH below.
add_library(appgrid_core SHARED ${APPGRID_COMMON_SOURCES})
# Private and consumed whole by our own binaries: export everything rather
# than mark every class (ECM hides symbols by default).
set_target_properties(appgrid_core PROPERTIES
    OUTPUT_NAME appgridcore
    CXX_VISIBILITY_PRESET default
    VISIBILITY_INLINES_HIDDEN OFF)
set(APPGRID_CORE_INSTALL_DIR "${KDE_INSTALL_LIBDIR}/appgrid")
install(TARGETS appgrid_core LIBRARY DESTINATION ${APPGRID_CORE_INSTALL_DIR})
# Where the applets and the daemon find it. A distro package knows its prefix:
# an absolute path to the private directory (Fedora's check-rpaths rejects ".."
# in an RPATH). The universal package is moved under ~/.local, so a path
# relative to each binary.
function(appgrid_find_core target from_dir)
    # KDEInstallDirs gives these relative to the prefix, or absolute when set so.
    foreach(_d from_dir core_dir)
        if(_d STREQUAL "core_dir")
            set(_p "${APPGRID_CORE_INSTALL_DIR}")
        else()
            set(_p "${from_dir}")
        endif()
        if(NOT IS_ABSOLUTE "${_p}")
            set(_p "${CMAKE_INSTALL_PREFIX}/${_p}")
        endif()
        set(_abs_${_d} "${_p}")
    endforeach()
    if(APPGRID_UNIVERSAL_BUILD)
        file(RELATIVE_PATH _rel "${_abs_from_dir}" "${_abs_core_dir}")
        set(_rpath "$ORIGIN/${_rel}")
    else()
        set(_rpath "${_abs_core_dir}")
    endif()
    set_target_properties(${target} PROPERTIES INSTALL_RPATH "${_rpath}")
endfunction()
# StandaloneClient (in the core) starts the daemon by D-Bus activation where
# the units are installed - so it runs through appgrid.service, in the
# session's slice - and launches the binary only where they are not.
if(APPGRID_DBUS_ACTIVATION)
    target_compile_definitions(appgrid_core PRIVATE APPGRID_DBUS_ACTIVATION)
endif()
kconfig_add_kcfg_files(appgrid_core GENERATE_MOC ${CMAKE_BINARY_DIR}/appgridconfig.kcfgc)
# The models QML reads (dev.xarbit.appgrid.models) are registered at runtime
# by AppGridQml::registerTypes() (qmltypes.cpp). Their QML_ELEMENT declarations
# feed only a qmltypes file for qmllint, built by a target of its own that
# nothing links: a qt_add_qml_module on the core, back when each applet .so
# linked its own static copy, registered the module from a static initializer
# in each, and plasmashell aborted when the second registered it again.
# Only where the tests (and the lint over them) are built: nothing ships it
# (review 2026-12-13, G23-DS).
if(BUILD_TESTING)
qt_policy(SET QTP0001 NEW)
add_library(appgrid_qml_lint STATIC
    src/abstractgroupedmodel.h src/appfiltermodel.h src/hiddenappsmodel.h src/recentappsmodel.h src/searchselection.h
    # Their bases and property types, so qmllint can follow them.
    src/appidsmodel.h src/filterproxymodel.h src/launchstatestore.h)
set_target_properties(appgrid_qml_lint PROPERTIES AUTOMOC ON)
target_link_libraries(appgrid_qml_lint PRIVATE appgrid_core)
qt_add_qml_module(appgrid_qml_lint
    URI dev.xarbit.appgrid.models
    VERSION 1.0
    NO_PLUGIN
    OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/qml/dev/xarbit/appgrid/models)
endif()
target_include_directories(appgrid_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src ${CMAKE_CURRENT_BINARY_DIR})
target_link_libraries(appgrid_core PUBLIC ${APPGRID_CORE_PUBLIC_LIBS} PRIVATE ${APPGRID_COMMON_LIBS})
target_compile_definitions(appgrid_core PUBLIC
    "APPGRID_VERSION=\"${APPGRID_VERSION_STRING}\""
    "TRANSLATION_DOMAIN=\"${APPGRID_APP_ID}\""
    "APPGRID_APP_ID=\"${APPGRID_APP_ID}\"")
if(APPGRID_UNIVERSAL_BUILD)
    target_link_libraries(appgrid_core PUBLIC Qt6::Network)
    target_compile_definitions(appgrid_core PUBLIC APPGRID_UNIVERSAL_BUILD)
endif()

# Warnings as errors for AppGrid's own code (opt-in, CI turns it on).
function(appgrid_strict_warnings target)
    if(APPGRID_STRICT_WARNINGS AND CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        set(_w -Wall -Wextra -Wunused -Wshadow -Wnon-virtual-dtor -Werror)
        if(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
            list(APPEND _w -Wunreachable-code-aggressive)
        endif()
        target_compile_options(${target} PRIVATE ${_w})
    endif()
endfunction()
appgrid_strict_warnings(appgrid_core)

# The applet code both plasmoid variants share; the daemon has no applet.
set(APPGRID_APPLET_SOURCES src/appgridplugin.cpp src/appgridplugin.h src/plasmoidservice.cpp src/plasmoidservice.h)
qt_add_dbus_adaptor(APPGRID_APPLET_SOURCES ${APPGRID_DBUS_PLASMOID_XML} plasmoidservice.h AppGridPlasmoidService plasmoidadaptor PlasmoidAdaptor)

# Build an AppGrid variant as a compiled-QML Plasma applet (#173): the QML is
# baked into the .so as PLAIN qrc resources at the root Plasma::Applet::qrcPath()
# expects (:/qt/qml/plasma/applet/<pluginId with / for .>/), with main.qml at the
# root. It is NOT a registered QML module — Plasma loads main.qml as a qrc file
# and the relative/directory imports (import "controllers", "../js/x.js") resolve
# from the resource at runtime. Keeping the QML as source (no qmlcachegen/AOT)
# avoids the QTP0004 qmldir requirement and stays version-portable. The applet
# metadata is embedded Id-free (pluginId derives from the filename), which is
# what silences the KCoreAddons "explicitly states an Id" warning.
function(appgrid_add_compiled_applet)
    cmake_parse_arguments(A "" "TARGET;VARIANT;METADATA" "SOURCES" ${ARGN})

    add_library(${A_TARGET} SHARED ${A_SOURCES} ${APPGRID_APPLET_SOURCES})
    set_target_properties(${A_TARGET} PROPERTIES PREFIX ""
        LIBRARY_OUTPUT_DIRECTORY "${CMAKE_LIBRARY_OUTPUT_DIRECTORY}/plasma/applets")
    target_link_libraries(${A_TARGET} PRIVATE appgrid_core Plasma::Plasma Plasma::PlasmaQuick)
    appgrid_strict_warnings(${A_TARGET})

    # qrc prefix mirrors Applet::qrcPath(): the pluginId (= the .so/target name)
    # with dots replaced by slashes.
    string(REPLACE "." "/" _idpath ${A_TARGET})
    set(_prefix "/qt/qml/plasma/applet/${_idpath}")
    set(_files)
    # The variant's entry → qrc root.
    set(_s ${CMAKE_CURRENT_SOURCE_DIR}/package/variants/${A_VARIANT}/main.qml)
    set_source_files_properties(${_s} PROPERTIES QT_RESOURCE_ALIAS main.qml)
    list(APPEND _files ${_s})
    # Plasma config entry + KConfigXT schema → qrc root (the flat layout Plasma's
    # compiled applets use; config.qml's "config/Foo.qml" sources resolve under it).
    # The config model is per-variant: config-<variant>.qml aliased to config.qml
    # when present, else the shared config.qml (today both variants use it: the
    # panel button only, the launcher being configured in the daemon's window).
    set(_cfg ${CMAKE_CURRENT_SOURCE_DIR}/package/contents/config/config-${A_VARIANT}.qml)
    if(NOT EXISTS ${_cfg})
        set(_cfg ${CMAKE_CURRENT_SOURCE_DIR}/package/contents/config/config.qml)
    endif()
    set_source_files_properties(${_cfg} PROPERTIES QT_RESOURCE_ALIAS config.qml)
    list(APPEND _files ${_cfg})
    set(_xml ${CMAKE_CURRENT_SOURCE_DIR}/package/contents/config/main.xml)
    set_source_files_properties(${_xml} PROPERTIES QT_RESOURCE_ALIAS main.xml)
    list(APPEND _files ${_xml})
    # Shared QML/JS under contents/ui/ → alias = path relative to contents/ui/,
    # preserving the subdir structure so the relative imports keep resolving.
    file(GLOB_RECURSE _ui CONFIGURE_DEPENDS
        ${CMAKE_CURRENT_SOURCE_DIR}/package/contents/ui/*.qml
        ${CMAKE_CURRENT_SOURCE_DIR}/package/contents/ui/*.js)
    foreach(_s ${_ui})
        file(RELATIVE_PATH _alias ${CMAKE_CURRENT_SOURCE_DIR}/package/contents/ui ${_s})
        set_source_files_properties(${_s} PROPERTIES QT_RESOURCE_ALIAS ${_alias})
        list(APPEND _files ${_s})
    endforeach()
    qt_add_resources(${A_TARGET} "${A_TARGET}_qml" PREFIX ${_prefix} FILES ${_files})

    # Embedded applet metadata, configured from the template (which carries no
    # KPlugin Id — the pluginId derives from the .so filename, so an explicit Id
    # would make KCoreAddons warn, #173). The embedded file is named
    # metadata-<variant>.json to match its K_PLUGIN_CLASS_WITH_JSON literal, so
    # moc can never resolve a different variant's metadata (or a stray
    # "metadata.json" left in a build tree) — a bare shared name was fragile
    # against moc's source-dir-first include resolution. The per-target embed
    # dir stays on the moc path.
    set(_embed ${CMAKE_BINARY_DIR}/embed/${A_TARGET})
    configure_file(${CMAKE_CURRENT_SOURCE_DIR}/${A_METADATA} ${_embed}/metadata-${A_VARIANT}.json @ONLY)
    set_property(TARGET ${A_TARGET} APPEND PROPERTY AUTOMOC_MOC_OPTIONS "-I${_embed}")

    install(TARGETS ${A_TARGET} DESTINATION ${KDE_INSTALL_PLUGINDIR}/plasma/applets)
    appgrid_find_core(${A_TARGET} "${KDE_INSTALL_PLUGINDIR}/plasma/applets")
endfunction()

# --- Center variant (custom Window with centered popup) ---
appgrid_add_compiled_applet(
    TARGET dev.xarbit.appgrid
    VARIANT center
    METADATA metadata.json.in
    SOURCES src/appgridplugin_register.cpp)

# --- Panel plasmoid (native Plasma popup near panel icon) ---
appgrid_add_compiled_applet(
    TARGET dev.xarbit.appgrid.panel
    VARIANT panel
    METADATA metadata-panel.json.in
    SOURCES src/appgridpanelplugin.cpp src/appgridpanelplugin.h
            src/popupsizepolicy.cpp src/popupsizepolicy.h)

# --- Standalone executable (own process → KWin window open/close effects) ---
# A plasmoid window lives in plasmashell, which KWin's Glide/Scale effects
# exclude. A separate `appgrid` binary gives the window class "appgrid", so it
# animates like KRunner. Reuses the common sources + the controller, plus a
# KConfigXT config class generated from the SAME schema the applet uses.


set(APPGRID_STANDALONE_SOURCES
    src/standalone/main.cpp
    src/standalone/appgridstandalone.cpp
    src/standalone/appgridstandalone.h
    src/standalone/configautosave.cpp
    src/standalone/configautosave.h
    src/standalone/residentquitguard.h
    src/standalone/settingswindow.cpp
    src/standalone/settingswindow.h
    src/standalone/standaloneoptions.cpp
    src/standalone/standaloneoptions.h)
qt_add_dbus_adaptor(APPGRID_STANDALONE_SOURCES ${APPGRID_DBUS_STANDALONE_XML} standalone/appgridstandalone.h AppGridStandalone standaloneadaptor StandaloneAdaptor)

add_executable(appgrid ${APPGRID_STANDALONE_SOURCES})
# KF6::ConfigGui supplies KConfigSkeleton (the generated AppGridConfig base);
# Widgets gives the KDE platform style and palette (QApplication).
# KIOWidgets is linked for one side effect: loading it registers the job UI
# delegate factory, so a failed launch shows KIO's error dialog. No symbol of
# it is called, so a distribution's -Wl,--as-needed (Arch's makepkg default)
# dropped it, and launches failed in silence (review 2026-12-13, G1-GLM). It
# alone is kept --no-as-needed; the rest is linked as the distribution links,
# so the daemon carries no library it does not call (the whole executable
# was --no-as-needed before, and namcap found ~20 unused).
set(CMAKE_LINK_LIBRARY_USING_KEEP "LINKER:--push-state,--no-as-needed" "<LINK_ITEM>" "LINKER:--pop-state")
set(CMAKE_LINK_LIBRARY_USING_KEEP_SUPPORTED TRUE)
target_link_libraries(appgrid PRIVATE appgrid_core KF6::ConfigGui Qt6::Widgets KF6::I18n KF6::I18nQml Plasma::Plasma Plasma::PlasmaQuick
    "$<LINK_LIBRARY:KEEP,KF6::KIOWidgets>")
appgrid_strict_warnings(appgrid)

# Bundle the shared QML the same way the applet does, but under a private prefix
# the executable loads from. main.qml sits as a sibling of views/, controllers/,
# js/ so its relative imports ("controllers", "../js/x.js", GridPanel, …)
# resolve identically to the applet.
# A function, so the QML tests load the very bundle the daemon does (tst_qml,
# review 2026-12-14 second round, D4-GLM).
function(appgrid_add_standalone_qml target)
    set(_files)
    set(_entry ${PROJECT_SOURCE_DIR}/package/standalone/main.qml)
    set_source_files_properties(${_entry} TARGET_DIRECTORY ${target} PROPERTIES QT_RESOURCE_ALIAS Main.qml)
    list(APPEND _files ${_entry})
    set(_cfgwin ${PROJECT_SOURCE_DIR}/package/standalone/ConfigWindow.qml)
    set_source_files_properties(${_cfgwin} TARGET_DIRECTORY ${target} PROPERTIES QT_RESOURCE_ALIAS ConfigWindow.qml)
    list(APPEND _files ${_cfgwin})
    file(GLOB_RECURSE _ui CONFIGURE_DEPENDS
        ${PROJECT_SOURCE_DIR}/package/contents/ui/*.qml
        ${PROJECT_SOURCE_DIR}/package/contents/ui/*.js)
    foreach(_s ${_ui})
        file(RELATIVE_PATH _alias ${PROJECT_SOURCE_DIR}/package/contents/ui ${_s})
        set_source_files_properties(${_s} TARGET_DIRECTORY ${target} PROPERTIES QT_RESOURCE_ALIAS ${_alias})
        list(APPEND _files ${_s})
    endforeach()
    qt_add_resources(${target} "${target}_standalone_qml" PREFIX "/qt/qml/appgrid" FILES ${_files})
endfunction()
appgrid_add_standalone_qml(appgrid)

install(TARGETS appgrid DESTINATION ${KDE_INSTALL_BINDIR})
appgrid_find_core(appgrid "${KDE_INSTALL_BINDIR}")
install(FILES dev.xarbit.appgrid.desktop DESTINATION ${KDE_INSTALL_APPDIR})
# The installed build's id, which the plasmoid holds a running daemon to.
install(FILES ${CMAKE_BINARY_DIR}/build-id DESTINATION ${KDE_INSTALL_DATADIR}/${APPGRID_APP_ID})

# On-demand activation: a D-Bus service file delegates to a Type=dbus systemd
# user unit (KRunner's model). A method call to dev.xarbit.appgrid then starts
# the installed build with --daemon and delivers the call. @KDE_INSTALL_FULL_BINDIR@
# bakes the absolute Exec path, which is why this is off for the relocatable
# universal build (the plasmoid falls back to launching the binary explicitly).
if(APPGRID_DBUS_ACTIVATION)
    configure_file(${CMAKE_CURRENT_SOURCE_DIR}/dev.xarbit.appgrid.service.in
                   ${CMAKE_BINARY_DIR}/dev.xarbit.appgrid.service @ONLY)
    configure_file(${CMAKE_CURRENT_SOURCE_DIR}/appgrid.service.in
                   ${CMAKE_BINARY_DIR}/appgrid.service @ONLY)
    install(FILES ${CMAKE_BINARY_DIR}/dev.xarbit.appgrid.service
            DESTINATION ${KDE_INSTALL_DBUSSERVICEDIR})
    install(FILES ${CMAKE_BINARY_DIR}/appgrid.service
            DESTINATION ${KDE_INSTALL_SYSTEMDUSERUNITDIR})
endif()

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
install(FILES icons/dev.xarbit.appgrid.applet.svg icons/dev.xarbit.appgrid.panel.applet.svg
        DESTINATION ${KDE_INSTALL_ICONDIR}/hicolor/scalable/apps)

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
        DESTINATION ${KDE_INSTALL_SYSCONFDIR}/xdg/autostart)

# --- Tests ---

if(BUILD_TESTING)
    enable_testing()
    add_subdirectory(tests)
endif()

feature_summary(WHAT ALL INCLUDE_QUIET_PACKAGES FATAL_ON_MISSING_REQUIRED_PACKAGES)
