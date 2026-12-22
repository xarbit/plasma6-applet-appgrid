# SPDX-FileCopyrightText: 2026 AppGrid Contributors
# SPDX-License-Identifier: GPL-2.0-or-later
#
# The .desktop files and the AppStream metainfo, translated: Name,
# GenericName and Comment in the menu and System Settings, the summary and
# description in Discover. Made at build time by msgfmt from the catalogs
# the interface uses (po/<lang>/dev.xarbit.appgrid.po); scripts/Messages.sh
# puts their strings in the template. Without msgfmt they install as they
# are, in English.
#
# appgrid_translated_file(<desktop|xml> <source> <out-var>) sets <out-var>
# to the file to install.

find_package(Gettext QUIET)

# msgfmt reads <lang>.po and a LINGUAS list from one directory; the
# catalogs live one per language directory, so they are copied flat.
set(APPGRID_PO_FLAT ${CMAKE_BINARY_DIR}/po-flat)
file(GLOB _appgrid_catalogs CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/po/*/dev.xarbit.appgrid.po)
set(_appgrid_languages)
set(APPGRID_PO_FLAT_FILES)
foreach(_catalog ${_appgrid_catalogs})
    get_filename_component(_language_dir ${_catalog} DIRECTORY)
    get_filename_component(_language ${_language_dir} NAME)
    configure_file(${_catalog} ${APPGRID_PO_FLAT}/${_language}.po COPYONLY)
    list(APPEND _appgrid_languages ${_language})
    list(APPEND APPGRID_PO_FLAT_FILES ${APPGRID_PO_FLAT}/${_language}.po)
endforeach()
list(JOIN _appgrid_languages "\n" _appgrid_linguas)
# Written only when it changes, so a configure does not rebuild them all.
file(CONFIGURE OUTPUT ${APPGRID_PO_FLAT}/LINGUAS CONTENT "${_appgrid_linguas}\n")

set(APPGRID_TRANSLATED_FILES)
function(appgrid_translated_file kind source out_var)
    if(NOT GETTEXT_MSGFMT_EXECUTABLE)
        set(${out_var} ${source} PARENT_SCOPE)
        return()
    endif()
    get_filename_component(_name ${source} NAME)
    set(_output ${CMAKE_BINARY_DIR}/translated/${_name})
    add_custom_command(OUTPUT ${_output}
        COMMAND sh ${CMAKE_CURRENT_SOURCE_DIR}/cmake/appgrid-translate-file.sh
                ${GETTEXT_MSGFMT_EXECUTABLE} ${kind} ${source} ${APPGRID_PO_FLAT} ${_output}
        DEPENDS ${source} ${APPGRID_PO_FLAT_FILES} ${APPGRID_PO_FLAT}/LINGUAS
                ${CMAKE_CURRENT_SOURCE_DIR}/cmake/appgrid-translate-file.sh
        COMMENT "Translating ${_name}"
        VERBATIM)
    set(APPGRID_TRANSLATED_FILES ${APPGRID_TRANSLATED_FILES} ${_output} PARENT_SCOPE)
    set(${out_var} ${_output} PARENT_SCOPE)
endfunction()

appgrid_translated_file(desktop ${CMAKE_CURRENT_SOURCE_DIR}/dev.xarbit.appgrid.desktop APPGRID_DESKTOP_FILE)
appgrid_translated_file(desktop ${CMAKE_CURRENT_SOURCE_DIR}/dev.xarbit.appgrid.kglobalaccel.desktop APPGRID_KGLOBALACCEL_FILE)
appgrid_translated_file(xml ${CMAKE_CURRENT_SOURCE_DIR}/dev.xarbit.appgrid.metainfo.xml APPGRID_METAINFO_FILE)
# The autostart entry, as System Settings > Autostart lists it (installed in
# AppGridInstalls.cmake, which says what it does).
set(APPGRID_AUTOSTART_EXEC "appgrid --at-login")
configure_file(${CMAKE_CURRENT_SOURCE_DIR}/dev.xarbit.appgrid.autostart.desktop.in
               ${CMAKE_BINARY_DIR}/dev.xarbit.appgrid.autostart.desktop @ONLY)
appgrid_translated_file(desktop ${CMAKE_BINARY_DIR}/dev.xarbit.appgrid.autostart.desktop APPGRID_AUTOSTART_FILE)
if(APPGRID_TRANSLATED_FILES)
    add_custom_target(appgrid_translated_files ALL DEPENDS ${APPGRID_TRANSLATED_FILES})
endif()
