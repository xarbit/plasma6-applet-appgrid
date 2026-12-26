#!/bin/sh
# SPDX-FileCopyrightText: 2026 AppGrid Contributors
# SPDX-License-Identifier: GPL-2.0-or-later
#
# The build's translated .desktop files and metainfo (the command the build
# runs, cmake/appgrid-translate-file.sh) carry a catalog's translations:
# German from tests/translatedfiles/de.po, the English kept.
#
#   test.sh <msgfmt> <source-dir> <work-dir>
set -eu
msgfmt=$1 src=$2 work=$3
translate="$src/cmake/appgrid-translate-file.sh"
fail() { echo "FAIL: $*" >&2; exit 1; }

sh "$translate" "$msgfmt" desktop "$src/dev.xarbit.appgrid.desktop" "$src/tests/translatedfiles" "$work/app.desktop"
grep -qx 'GenericName=Application Launcher' "$work/app.desktop" || fail "the English GenericName went"
grep -qx 'GenericName\[de\]=Anwendungsstarter' "$work/app.desktop" || fail "no German GenericName"
grep -qx 'Exec=appgrid' "$work/app.desktop" || fail "the rest of the entry changed"

sh "$translate" "$msgfmt" desktop "$src/dev.xarbit.appgrid.kglobalaccel.desktop" "$src/tests/translatedfiles" "$work/shortcut.desktop"
grep -qx 'Name\[de\]=Im Kompaktmodus öffnen' "$work/shortcut.desktop" || fail "no German shortcut action name"
grep -qx 'X-KDE-Shortcuts=Ctrl+Meta+Space' "$work/shortcut.desktop" || fail "the shortcut changed"

sh "$translate" "$msgfmt" xml "$src/dev.xarbit.appgrid.metainfo.xml" "$src/tests/translatedfiles" "$work/metainfo.xml"
grep -q '<summary xml:lang="de">Ein Anwendungsstarter für KDE Plasma, selbst angeordnet</summary>' "$work/metainfo.xml" || fail "no German summary"
grep -q '<summary>An application launcher for KDE Plasma that you arrange yourself</summary>' "$work/metainfo.xml" || fail "the English summary went"
echo PASS
