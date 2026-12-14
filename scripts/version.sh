#!/bin/sh
# SPDX-FileCopyrightText: 2026 AppGrid Contributors
# SPDX-License-Identifier: GPL-2.0-or-later
#
# The project version - X.Y.Z, as the project() line of CMakeLists.txt states
# it, the one place it is written. The workflows, the PKGBUILDs and
# release.sh read it here; package.nix cannot run a script and matches the
# same three components itself.
#
#   scripts/version.sh [SOURCE_DIR]
set -eu
dir=${1:-$(dirname "$0")/..}
v=$(sed -n 's/^project(AppGrid VERSION \([0-9][0-9]*\.[0-9][0-9]*\.[0-9][0-9]*\)[ )].*/\1/p' "$dir/CMakeLists.txt")
if [ -z "$v" ]; then
    echo "version.sh: no X.Y.Z in the project() line of $dir/CMakeLists.txt" >&2
    exit 1
fi
echo "$v"
