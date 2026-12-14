#!/usr/bin/env bash
# SPDX-FileCopyrightText: 2026 AppGrid Contributors
# SPDX-License-Identifier: GPL-2.0-or-later
#
# release.sh <version>
#
# One-shot local release dance. Bumps every hardcoded version site,
# regenerates CHANGELOG.md, drops a placeholder <release> entry in
# the AppStream metainfo, then creates the commit + annotated tag.
# Push is intentionally NOT automated — the script prints the exact
# command and stops so you can review the diff and back out cheaply.
#
# Templated version sites (metadata*.json.in, packaging/aur/PKGBUILD*.in,
# packaging/rpm/appgrid.spec.in, packaging/universal/build-package.sh)
# pull from CMakeLists.txt / CI env at build time and need no bump here.

set -euo pipefail

cd "$(git rev-parse --show-toplevel)"

usage() {
    cat <<EOF
usage: $0 <version>
   e.g. $0 1.9.0      stable
        $0 1.9.0-rc.1 release candidate
EOF
    exit 1
}

VER="${1:-}"
[ -z "$VER" ] && usage
# Loose semver gate — accepts X.Y.Z and X.Y.Z-rc.N / -beta.N etc.
if [[ ! "$VER" =~ ^[0-9]+\.[0-9]+\.[0-9]+(-[A-Za-z0-9.]+)?$ ]]; then
    echo "error: '$VER' is not a valid semver tag" >&2
    exit 1
fi

TAG="v$VER"

if git rev-parse "$TAG" >/dev/null 2>&1; then
    echo "error: tag $TAG already exists" >&2
    exit 1
fi

if ! git diff --quiet HEAD -- .; then
    echo "error: working tree dirty — commit or stash first" >&2
    git status --short
    exit 1
fi

# --- Branch guard ---
# An X.Y.* release belongs on maintenance/X.Y.x once that line has branched off
# main; main itself only ever tags the in-development minor. Refuse a release
# from the wrong branch so a 1.9.x tag can't land on main (or vice versa).
BRANCH="$(git rev-parse --abbrev-ref HEAD)"
MINOR="${VER%%-*}"   # 1.9.0-rc.1 -> 1.9.0
MINOR="${MINOR%.*}"  # 1.9.0      -> 1.9
MAINT="maintenance/${MINOR}.x"
if git rev-parse --verify -q "$MAINT" >/dev/null 2>&1; then
    if [ "$BRANCH" != "$MAINT" ]; then
        echo "error: $TAG is a ${MINOR}.x release but you're on '$BRANCH'." >&2
        echo "       that line has branched off — release it from $MAINT." >&2
        exit 1
    fi
elif [ "$BRANCH" != "main" ]; then
    echo "error: no $MAINT branch yet, so $TAG should be tagged on main," >&2
    echo "       not '$BRANCH'." >&2
    exit 1
fi

echo "=== release v$VER on $BRANCH ==="

# --- 1. CMakeLists.txt: project(AppGrid VERSION X.Y.Z) ---
# Strip any -rc.N suffix because CMake's project(... VERSION) wants pure
# numerics; the tag carries the suffix instead.
CMAKE_VER="${VER%%-*}"
sed -i -E "s/project\(AppGrid VERSION [0-9.]+ /project(AppGrid VERSION $CMAKE_VER /" CMakeLists.txt
# Read back the way every recipe reads it: a malformed line fails here.
if [ "$(sh scripts/version.sh)" != "$CMAKE_VER" ]; then
    echo "error: CMakeLists.txt now says '$(sh scripts/version.sh 2>&1)', not $CMAKE_VER" >&2
    exit 1
fi
echo "  CMakeLists.txt    -> project(AppGrid VERSION $CMAKE_VER)"

# --- 2. PKGBUILD: pkgver=X.Y.Z + reset pkgrel ---
sed -i -E "s/^pkgver=.*/pkgver=$CMAKE_VER/" PKGBUILD
sed -i -E "s/^pkgrel=.*/pkgrel=1/"          PKGBUILD
echo "  PKGBUILD          -> pkgver=$CMAKE_VER pkgrel=1"

# --- 3. AppStream metainfo: insert new <release> at top of <releases> ---
# Stable versions only: rc / beta tags stay out of the AppStream release list,
# or Discover shows them as releases (155046f dropped them by hand once).
TODAY="$(date -u +%Y-%m-%d)"
if [[ "$VER" == *-* ]]; then
    echo "  metainfo          -> pre-release $VER: skipped"
else
    # A stable entry already there is left; a development one - written while
    # the version was being made - becomes the release, dated today, its
    # description kept (review 2026-12-14, G12-DS: 2.0.0 would have shipped
    # June's date as "development").
    python3 - "$VER" "$TODAY" <<'PY'
import sys, re, pathlib
ver, date = sys.argv[1], sys.argv[2]
p = pathlib.Path("dev.xarbit.appgrid.metainfo.xml")
src = p.read_text()
existing = re.search(r'<release version="' + re.escape(ver) + r'"[^>]*>', src)
if existing:
    if 'type="development"' not in existing.group(0):
        print("  metainfo          -> stable release entry already there, left")
        sys.exit(0)
    src = src.replace(existing.group(0), f'<release version="{ver}" date="{date}" type="stable">', 1)
    p.write_text(src)
    print(f"  metainfo          -> development entry released: {date}, stable")
    sys.exit(0)
new = f"""        <release version="{ver}" date="{date}" type="stable">
            <description>
                <p>See CHANGELOG.md for the full list of changes.</p>
            </description>
        </release>
"""
patched, n = re.subn(r"(    <releases>\n)", r"\1" + new, src, count=1)
if n != 1:
    sys.exit("metainfo: <releases> opening tag not found")
p.write_text(patched)
print(f'  metainfo          -> + <release version="{ver}" date="{date}"/>')
PY
fi

# --- 4. Regenerate CHANGELOG.md ---
./scripts/changelog.sh "$TAG" >/dev/null # its section named $TAG, not [Unreleased]
echo "  CHANGELOG.md      -> regenerated"

# --- 5. Review gate ---
echo
echo "=== diff ==="
git --no-pager diff --stat -- CMakeLists.txt PKGBUILD dev.xarbit.appgrid.metainfo.xml CHANGELOG.md

echo
read -r -p "commit + tag $TAG? [y/N] " ans
[[ "$ans" =~ ^[Yy]$ ]] || { echo "aborted — files left modified for review"; exit 1; }

# --- 6. Commit + tag ---
git add CMakeLists.txt PKGBUILD dev.xarbit.appgrid.metainfo.xml CHANGELOG.md
git commit -m "chore: release $TAG"
git tag -a "$TAG" -m "Release $TAG"

echo
echo "tagged $TAG. push with:"
echo "  git push origin $(git rev-parse --abbrev-ref HEAD) --follow-tags"
echo
echo "release.yml will pick up the tag push and build the universal packages."
