#!/bin/sh
# SPDX-FileCopyrightText: 2026 AppGrid Contributors
# SPDX-License-Identifier: GPL-2.0-or-later
#
# The release notes of one version: its section of CHANGELOG.md, which
# release.sh renders before it tags, without the heading. Fails when the
# changelog has no section for it.
#
#   scripts/release-notes.sh VERSION [CHANGELOG]
set -eu
version=$1
changelog=${2:-$(dirname "$0")/../CHANGELOG.md}
notes=$(awk -v heading="## [$version]" '
    index($0, heading) == 1 { found = 1; next }
    found && /^## \[/ { exit }
    found { print }
' "$changelog")
if [ -z "$(printf '%s' "$notes" | tr -d '[:space:]')" ]; then
    echo "release-notes.sh: no section for $version in $changelog" >&2
    exit 1
fi
printf '%s\n' "$notes"
