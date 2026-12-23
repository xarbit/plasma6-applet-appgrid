# SPDX-FileCopyrightText: 2026 AppGrid Contributors
# SPDX-License-Identifier: GPL-2.0-or-later
#
# The targets: the core library, the two applets, the daemon and its QML.
# Included from the top CMakeLists.txt, in its scope: its variables and
# functions are this file's, and CMAKE_CURRENT_SOURCE_DIR is the project's
# root (review 2026-12-14 second round, R4-DS (G): one 729-line file).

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
    get_filename_component(_from "${from_dir}" ABSOLUTE BASE_DIR "${CMAKE_INSTALL_PREFIX}")
    get_filename_component(_core "${APPGRID_CORE_INSTALL_DIR}" ABSOLUTE BASE_DIR "${CMAKE_INSTALL_PREFIX}")
    if(APPGRID_UNIVERSAL_BUILD)
        file(RELATIVE_PATH _rel "${_from}" "${_core}")
        set(_rpath "$ORIGIN/${_rel}")
    else()
        set(_rpath "${_core}")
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
    src/apps/abstractgroupedmodel.h src/apps/appfiltermodel.h src/apps/hiddenappsmodel.h src/usage/recentappsmodel.h src/search/searchselection.h src/system/plasmaactions.h src/ui/iconshadow.h
    # Their bases and property types, so qmllint can follow them.
    src/apps/appidsmodel.h src/apps/filterproxymodel.h src/state/launchstatestore.h)
set_target_properties(appgrid_qml_lint PROPERTIES AUTOMOC ON)
# Qt's type registrations include each header by its bare name: the folders
# they are in, for this lint-only target alone.
target_include_directories(appgrid_qml_lint PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src/apps ${CMAKE_CURRENT_SOURCE_DIR}/src/state ${CMAKE_CURRENT_SOURCE_DIR}/src/usage
    ${CMAKE_CURRENT_SOURCE_DIR}/src/search ${CMAKE_CURRENT_SOURCE_DIR}/src/system ${CMAKE_CURRENT_SOURCE_DIR}/src/ui)
target_link_libraries(appgrid_qml_lint PRIVATE appgrid_core PW::KWorkspace)
qt_add_qml_module(appgrid_qml_lint
    URI dev.xarbit.appgrid.models
    VERSION 1.0
    DEPENDENCIES QtQuick # IconShadow is an Item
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
set(APPGRID_APPLET_SOURCES src/plugin/appgridplugin.cpp src/plugin/appgridplugin.h src/plugin/plasmoidservice.cpp src/plugin/plasmoidservice.h)
qt_add_dbus_adaptor(APPGRID_APPLET_SOURCES ${APPGRID_DBUS_PLASMOID_XML} plugin/plasmoidservice.h AppGridPlasmoidService plasmoidadaptor PlasmoidAdaptor)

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

# --- Center variant: "AppGrid Launcher", the button for the daemon's window ---
# Its plugin id was dev.xarbit.appgrid until 2.0: the app's own id, so Plasma's
# widget explorer showed the app icon (an icon named like the plugin id comes
# first) instead of the widget's sketch. An update script moves existing
# widgets (package/updates/).
appgrid_add_compiled_applet(
    TARGET dev.xarbit.appgrid.launcher
    VARIANT center
    METADATA metadata.json.in
    SOURCES src/plugin/appgridplugin_register.cpp)

# --- Panel plasmoid (native Plasma popup near panel icon) ---
appgrid_add_compiled_applet(
    TARGET dev.xarbit.appgrid.panel
    VARIANT panel
    METADATA metadata-panel.json.in
    SOURCES src/plugin/appgridpanelplugin.cpp src/plugin/appgridpanelplugin.h
            src/plugin/popupsizepolicy.cpp src/plugin/popupsizepolicy.h)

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
    src/standalone/credits.cpp
    src/standalone/credits.h
    src/standalone/hiddenwindowtrim.cpp
    src/standalone/hiddenwindowtrim.h
    src/standalone/loginstart.cpp
    src/standalone/loginstart.h
    src/standalone/residentquitguard.h
    src/standalone/settingsprocess.cpp
    src/standalone/settingsprocess.h
    src/standalone/settingswindow.cpp
    src/standalone/settingswindow.h
    src/standalone/standaloneoptions.cpp
    src/standalone/standaloneoptions.h
    src/standalone/windowconfigurator.cpp
    src/standalone/windowconfigurator.h)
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
target_link_libraries(appgrid PRIVATE appgrid_core KF6::ConfigGui KF6::WindowSystem Qt6::Widgets KF6::I18n KF6::I18nQml Plasma::Plasma Plasma::PlasmaQuick
    LayerShellQt::Interface PW::KWorkspace
    "$<LINK_LIBRARY:KEEP,KF6::KIOWidgets>")
appgrid_strict_warnings(appgrid)
# A position-independent executable that reaches Qt's data (staticMetaObject
# and the like) and the core's through the GOT, never by copy relocation.
# Arch's Qt is built with -mno-direct-extern-access and refuses a copy
# relocation at load; OpenMandriva's crashed in the first signal. Built
# where Qt is not (the universal package, on Fedora), the daemon had them,
# and was no PIE at all: POSITION_INDEPENDENT_CODE links with -pie only
# after check_pie_supported() (universal package on seven distros,
# 2026-12-17). packaging/universal/ci-build.sh checks the result.
include(CheckPIESupported)
check_pie_supported()
include(CheckCXXCompilerFlag)
check_cxx_compiler_flag(-mno-direct-extern-access APPGRID_NO_DIRECT_EXTERN_ACCESS)
if(APPGRID_NO_DIRECT_EXTERN_ACCESS)
    target_compile_options(appgrid PRIVATE -mno-direct-extern-access)
endif()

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
install(FILES ${APPGRID_DESKTOP_FILE} DESTINATION ${KDE_INSTALL_APPDIR})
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
