#!/bin/sh
# SPDX-FileCopyrightText: 2026 AppGrid Contributors
# SPDX-License-Identifier: GPL-2.0-or-later
#
# Translation String Extraction Script
# =====================================
#
# This script extracts all translatable strings from QML and C++ source files
# into a .pot (Portable Object Template) file. The .pot file serves as the
# master template from which per-language .po files are created and updated.
#
# How the translation pipeline works:
#
#   1. Run this script        -> generates/updates  po/dev.xarbit.appgrid.pot
#   2. With --merge           -> updates each       po/<lang>/dev.xarbit.appgrid.po
#   3. Translators fill in msgstr entries in the .po files
#   4. CMake (ki18n_install)   -> compiles .po to    .mo files at build time
#   5. At runtime, KDE's i18n  -> loads .mo files from /usr/share/locale/
#
# Usage (runs from anywhere — it cd's to the project root itself):
#   scripts/Messages.sh            # extract strings into .pot
#   scripts/Messages.sh --merge    # and merge every .po with it, before the
#                                  # string freeze and each release
#
# Notes:
#   - QML files use i18nd("dev.xarbit.appgrid", "string") for explicit domain lookup
#   - C++ files use i18nd("dev.xarbit.appgrid", "string") from KLocalizedString
#   - The -k flags below tell xgettext which function signatures to scan for

# Run from the project root regardless of the caller's CWD; the paths below
# (package/contents/ui, src, po) and $PWD are relative to it.
cd "$(dirname "$0")/.."

# xgettext flags for KDE i18n function signatures:
#   -ki18n:1        -> i18n("string")               (1st arg is the message)
#   -ki18nc:1c,2    -> i18nc("context", "string")   (1st is context, 2nd is message)
#   -ki18np:1,2     -> i18np("singular", "plural")
#   -ki18nd:2       -> i18nd("domain", "string")    (2nd arg is the message)
#   -ki18ndc:2c,3   -> i18ndc("domain", "context", "string")
XGETTEXT_FLAGS="--from-code=UTF-8 -kde -ci18n -ki18n:1 -ki18nc:1c,2 -ki18np:1,2 \
    -ki18ncp:1c,2,3 -ktr2i18n:1 -kI18N_NOOP:1 -kI18N_NOOP2:1c,2 \
    -kaliasLocale -kki18n:1 -kki18nc:1c,2 -kki18np:1,2 -kki18ncp:1c,2,3 \
    -kkli18n:1 -kkli18nc:1c,2 -kkli18np:1,2 -kkli18ncp:1c,2,3"

# A failing step stops the script, and the template is replaced only once
# it is complete (review 2026-12-14, G11-DS: a failed xgettext left a
# broken one in place).
set -eu

# Output directory for .pot and temp files (defaults to "po")
PODIR="${podir:-po}"

# Bug report URL included in the .pot header
BUGADDR="https://github.com/xarbit/plasma6-applet-appgrid/issues"

# Collect all translatable source files (QML + C++) into a temp list
# All QML (and the JS libraries that translate, js/menuentries.js) under
# package/: the shared UI, the settings sidebars (contents/config)
# and the standalone daemon's settings window.
# Build trees (src/build from makepkg, build-*) are not sources: their
# generated files would only add noise (G12-GLM).
{ find package \( -name '*.qml' -o -name '*.js' \) -not -path '*/build*'
  find src -name '*.cpp' -not -path '*/build*'; } | sort > "${PODIR}/sourcefiles.list"

# Run xgettext to extract strings into the .pot template.
# Additional -k flags for domain-aware i18nd/i18ndc variants used in this project.
# --language=C: xgettext has no QML parser, so by suffix it warns "unknown type
# ... trying C" once per .qml file. The i18n* calls are plain function-call
# syntax that the C scanner extracts fine, so we just pick C explicitly —
# silences the per-file warnings, identical output. (C++ is not used: it errors
# on non-ASCII string literals in the QML even with --from-code.)
xgettext ${XGETTEXT_FLAGS} --language=C --msgid-bugs-address="${BUGADDR}" \
    -ki18nd:2 -ki18ndc:2c,3 -ki18ndp:2,3 -ki18ndcp:2c,3,4 \
    -kki18nd:2 -kki18ndc:2c,3 -kki18ndp:2,3 -kki18ndcp:2c,3,4 \
    --files-from="${PODIR}/sourcefiles.list" \
    -D "${PWD}" -o "${PODIR}/dev.xarbit.appgrid.pot.new"
# The .desktop files' Name / GenericName / Comment (the menu, System
# Settings' shortcuts) and the AppStream metainfo's text (Discover), into
# the same template: CMake makes the translated files from the same
# catalogs (cmake/AppGridTranslatedFiles.cmake). gettext's own rules read
# them: Desktop for the .desktop files, its metainfo ITS rules for the XML.
xgettext --from-code=UTF-8 --language=Desktop --join-existing --msgid-bugs-address="${BUGADDR}" \
    -D "${PWD}" -o "${PODIR}/dev.xarbit.appgrid.pot.new" \
    dev.xarbit.appgrid.desktop dev.xarbit.appgrid.kglobalaccel.desktop \
    dev.xarbit.appgrid.autostart.desktop.in
xgettext --from-code=UTF-8 --join-existing --msgid-bugs-address="${BUGADDR}" \
    -D "${PWD}" -o "${PODIR}/dev.xarbit.appgrid.pot.new" \
    dev.xarbit.appgrid.metainfo.xml
mv "${PODIR}/dev.xarbit.appgrid.pot.new" "${PODIR}/dev.xarbit.appgrid.pot"

# Each catalogue follows the template; strings gone from the code are dropped,
# not kept as #~ entries (git history has them).
if [ "${1:-}" = "--merge" ]; then
    for po in "${PODIR}"/*/dev.xarbit.appgrid.po; do
        msgmerge --quiet --update --backup=none "$po" "${PODIR}/dev.xarbit.appgrid.pot"
        msgattrib --no-obsolete -o "$po" "$po"
    done
fi

# Clean up temp file
rm -f "${PODIR}/sourcefiles.list"
