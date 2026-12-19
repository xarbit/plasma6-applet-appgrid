#!/bin/sh
# SPDX-FileCopyrightText: 2026 AppGrid Contributors
# SPDX-License-Identifier: GPL-2.0-or-later
#
# A .desktop file or an AppStream metainfo with its translations merged in,
# from a directory of <lang>.po catalogs and their LINGUAS list. The build
# (cmake/AppGridTranslatedFiles.cmake) and its test run this one command.
#
#   appgrid-translate-file.sh <msgfmt> <desktop|xml> <source> <po-dir> <output>
set -eu
msgfmt=$1 kind=$2 source=$3 podir=$4 output=$5
mkdir -p "$(dirname "$output")"
exec "$msgfmt" "--$kind" --template="$source" -d "$podir" -o "$output"
