# SPDX-FileCopyrightText: 2026 AppGrid Contributors
# SPDX-License-Identifier: GPL-2.0-or-later
#
# Each applet metadata file must ask for the Plasma 6 plasmoid API, 6.0 (see
# tests/CMakeLists.txt). FILES: the files, separated by "|".
string(REPLACE "|" ";" _files "${FILES}")
foreach(_file IN LISTS _files)
    file(READ "${_file}" _json)
    string(JSON _api GET "${_json}" "X-Plasma-API-Minimum-Version")
    if(NOT _api STREQUAL "6.0")
        message(FATAL_ERROR "${_file}: X-Plasma-API-Minimum-Version is ${_api}, not 6.0 - Plasma's widget explorer would call the widget unsupported")
    endif()
endforeach()
