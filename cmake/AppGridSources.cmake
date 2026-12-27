# SPDX-FileCopyrightText: 2026 AppGrid Contributors
# SPDX-License-Identifier: GPL-2.0-or-later
#
# The C++ sources the core library is built from.
# Included from the top CMakeLists.txt, in its scope: its variables and
# functions are this file's, and CMAKE_CURRENT_SOURCE_DIR is the project's
# root (review 2026-12-14 second round, R4-DS (G): one 729-line file).

# --- Shared C++ sources (both variants) ---
# Everything except the per-variant plugin register (appgridplugin_register.cpp
# for center, appgridpanelplugin.* for panel), which the calls add inline.
set(APPGRID_COMMON_SOURCES
    src/favorites/activityscope.cpp
    src/favorites/activityscope.h
    src/apps/appactionid.cpp
    src/state/appgridconfigbase.cpp
    src/state/appgridconfigbase.h
    src/system/applauncher.cpp
    src/system/applauncher.h
    src/apps/appresolver.cpp
    src/apps/appresolver.h
    src/apps/documentinfo.cpp
    src/apps/webicons.cpp
    src/apps/webicons.h
    src/apps/documentinfo.h
    src/common/iconname.h
    src/common/appgridfiles.h
    src/system/launchservice.cpp
    src/system/launchservice.h
    src/apps/appactionid.h
    src/core/appgridcontroller.cpp
    src/core/appgridcore.cpp
    src/core/appgridcore.h
    src/core/appgridcontroller.h
    src/favorites/activitynames.cpp
    src/favorites/appgridfavoritesmodel.cpp
    src/favorites/appgridfavoritesmodel.h
    src/apps/favoriteid.cpp
    src/apps/favoriteid.h
    src/favorites/favoritekey.cpp
    src/favorites/favoritekey.h
    src/favorites/controllerfavorites.cpp
    src/favorites/controllerfavorites.h
    src/core/controllerfeatures.cpp
    src/core/controllerfeatures.h
    src/favorites/favoritesfeature.cpp
    src/favorites/favoritesfeature.h
    src/favorites/favoritesstore.cpp
    src/favorites/favoritesstore.h
    src/system/appstreamresolver.cpp
    src/common/memorytrim.h
    src/system/appstreamresolver.h
    src/apps/appmodel.cpp
    src/apps/appmodel.h
    src/apps/appmodelassembly.cpp
    src/apps/appmodelassembly.h
    src/apps/appfields.cpp
    src/apps/appfields.h
    src/apps/appfieldscache.cpp
    src/apps/appidsmodel.cpp
    src/apps/appidsmodel.h
    src/apps/appfieldscache.h
    src/apps/appfiltermodel.cpp
    src/apps/appranking.cpp
    src/apps/appranking.h
    src/apps/appsearch.cpp
    src/apps/appsearch.h
    src/apps/searchterms.cpp
    src/apps/searchterms.h
    src/apps/approwindex.cpp
    src/apps/approwindex.h
    src/apps/defaultappsprovider.cpp
    src/apps/defaultappsprovider.h
    src/apps/defaultappsresolver.cpp
    src/apps/defaultappsresolver.h
    src/apps/appfiltermodel.h
    src/menu/categorylayout.cpp
    src/menu/categorylayout.h
    src/menu/categoryqueries.cpp
    src/menu/categoryqueries.h
    src/menu/categoryrowsmodel.cpp
    src/menu/categoryrowsmodel.h
    src/core/qmltypes.cpp
    src/core/qmltypes.h
    src/system/discoverbackends.cpp
    src/system/discoverbackends.h
    src/apps/hiddenappsmodel.cpp
    src/apps/hiddenappsmodel.h
    src/apps/installsource.cpp
    src/usage/recentappsmodel.cpp
    src/usage/recentappsmodel.h
    src/apps/installsource.h
    src/state/appletmigration.cpp
    src/state/appletmigration.h
    src/apps/appurl.h
    src/state/configcleanup.cpp
    src/state/configcleanup.h
    src/system/localsystem.cpp
    src/system/localsystem.h
    src/search/runnerresults.cpp
    src/system/standaloneclient.cpp
    src/system/standaloneclient.h
    src/search/runnerresults.h
    src/apps/searchranking.cpp
    src/apps/searchranking.h
    src/state/hiddenapps.cpp
    src/state/hiddenapps.h
    src/apps/favoriteorder.h
    src/state/launchstatestore.cpp
    src/state/sharedsettings.cpp
    src/state/sharedsettings.h
    src/state/launchstatestore.h
    src/common/keyvaluelist.h
    src/state/favoritesfolderlogic.cpp
    src/state/favoritesfolderlogic.h
    src/apps/abstractgroupedmodel.cpp
    src/apps/abstractgroupedmodel.h
    src/favorites/favoritesgroupedmodel.cpp
    src/favorites/favoritesgroupedmodel.h
    src/menu/menudocument.cpp
    src/menu/menudocument.h
    src/menu/menuedits.cpp
    src/menu/menuedits.h
    src/menu/menustore.cpp
    src/menu/menustore.h
    src/menu/menuscanner.cpp
    src/menu/menuscanner.h
    src/menu/menutree.cpp
    src/menu/menutree.h
    src/menu/menutreemodel.cpp
    src/menu/menutreemodel.h
    src/menu/menutreesource.cpp
    src/menu/menutreesource.h
    src/search/runnerfiltermodel.cpp
    src/search/runnerfiltermodel.h
    src/search/unifiedsearchmodel.cpp
    src/search/unifiedsearchmodel.h
    src/usage/appusage.cpp
    src/usage/appusage.h
    src/usage/appsquery.h
    src/usage/usedapps.cpp
    src/usage/usedapps.h
    src/common/kastatsresources.cpp
    src/common/kastatsresources.h
    src/usage/newappstracker.cpp
    src/usage/newappstracker.h
    src/search/runnerservice.cpp
    src/search/runnerservice.h
    src/state/widgetsettings.cpp
    src/state/widgetsettings.h
    src/search/searchselection.cpp
    src/search/searchselection.h
    src/system/plasmaactions.cpp
    src/system/plasmaactions.h
    src/system/sessionactions.h
    src/system/buspresence.cpp
    src/system/buspresence.h
    src/system/plasmoidclient.cpp
    src/system/plasmoidclient.h
    src/system/plasmoidbus.cpp
    src/system/plasmoidbus.h
    src/system/systemactions.cpp
    src/system/systemactions.h
    src/ui/iconshadow.cpp
    src/ui/iconshadow.h
    src/usage/frecencyscoring.cpp
    src/usage/frecencyscoring.h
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
    list(APPEND APPGRID_COMMON_SOURCES src/system/updatechecker.cpp src/system/updatechecker.h)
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

# The launcher's settings class (AppGridConfig on appgridrc), generated from
# the applet's config/main.xml so the two never drift: identical entries, only
# the backing file differs. In the core: the daemon and the panel applet (which
# shares the daemon's settings, Z2) both use it.
set(_appgrid_kcfg ${CMAKE_BINARY_DIR}/appgridconfig.kcfg)
file(READ ${CMAKE_CURRENT_SOURCE_DIR}/package/contents/config/main.xml _appgrid_main_xml)
string(FIND "${_appgrid_main_xml}" "<kcfgfile name=\"\"/>" _appgrid_kcfgfile_at)
if(_appgrid_kcfgfile_at EQUAL -1)
    # The rewrite would miss, and the settings class read the process's own
    # file instead of appgridrc (review 2026-12-22, G1).
    message(FATAL_ERROR "package/contents/config/main.xml: no <kcfgfile name=\"\"/> to point at appgridrc")
endif()
string(REPLACE "<kcfgfile name=\"\"/>" "<kcfgfile name=\"appgridrc\"/>" _appgrid_main_xml "${_appgrid_main_xml}")
# Written only when it changed: rewritten, it was newer than the generated
# settings class on every configure, which rebuilt it and all that includes
# it (review 2026-12-15, G15-SO).
file(WRITE ${_appgrid_kcfg}.new "${_appgrid_main_xml}")
file(COPY_FILE ${_appgrid_kcfg}.new ${_appgrid_kcfg} ONLY_IF_DIFFERENT)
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
