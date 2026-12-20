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
    src/webicons.cpp
    src/webicons.h
    src/documentinfo.h
    src/iconname.h
    src/appgridfiles.h
    src/launchservice.cpp
    src/launchservice.h
    src/appactionid.h
    src/appgridcontroller.cpp
    src/appgridcore.cpp
    src/appgridcore.h
    src/appgridcontroller.h
    src/activitynames.cpp
    src/appgridfavoritesmodel.cpp
    src/appgridfavoritesmodel.h
    src/favoriteid.cpp
    src/favoriteid.h
    src/favoritekey.cpp
    src/favoritekey.h
    src/controllerfavorites.cpp
    src/controllerfavorites.h
    src/controllerfeatures.cpp
    src/controllerfeatures.h
    src/favoritesfeature.cpp
    src/favoritesfeature.h
    src/favoritesstore.cpp
    src/favoritesstore.h
    src/appstreamresolver.cpp
    src/memorytrim.h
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
    src/categorylayout.cpp
    src/categorylayout.h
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
    src/hiddenapps.cpp
    src/hiddenapps.h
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
    src/menudocument.cpp
    src/menudocument.h
    src/menuedits.cpp
    src/menuedits.h
    src/menustore.cpp
    src/menustore.h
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
    src/appusage.cpp
    src/appusage.h
    src/appsquery.h
    src/usedapps.cpp
    src/usedapps.h
    src/kastatsresources.cpp
    src/kastatsresources.h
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
    src/plasmaactions.cpp
    src/plasmaactions.h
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

# The launcher's settings class (AppGridConfig on appgridrc), generated from
# the applet's config/main.xml so the two never drift: identical entries, only
# the backing file differs. In the core: the daemon and the panel applet (which
# shares the daemon's settings, Z2) both use it.
set(_appgrid_kcfg ${CMAKE_BINARY_DIR}/appgridconfig.kcfg)
file(READ ${CMAKE_CURRENT_SOURCE_DIR}/package/contents/config/main.xml _appgrid_main_xml)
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
