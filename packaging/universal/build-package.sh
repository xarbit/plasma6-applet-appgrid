#!/usr/bin/env bash
# SPDX-FileCopyrightText: 2026 AppGrid Contributors
# SPDX-License-Identifier: GPL-2.0-or-later
#
# Builds the universal package tarball:
#   appgrid-universal-<version>-<arch>.tar.gz
#
# Run from the project root with a built tree present (cmake -B build ...).
# CI uses this; locally you can run it after a full build to sanity-check.
#
# Usage:
#   packaging/universal/build-package.sh <version> <arch> <build-dir> <out-dir>

set -eu

if [ "$#" -ne 4 ]; then
    echo "usage: $0 <version> <arch> <build-dir> <out-dir>" >&2
    exit 2
fi

VERSION="$1"
ARCH="$2"
BUILD_DIR="$3"
OUT_DIR="$4"

# Resolve to absolute paths so we can cd around freely later.
mkdir -p "$OUT_DIR"
OUT_DIR="$(cd "$OUT_DIR" && pwd)"
BUILD_DIR="$(cd "$BUILD_DIR" && pwd)"
PROJECT_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
PKG_NAME="appgrid-universal-${VERSION}-${ARCH}"
STAGE_DIR=$(mktemp -d)
trap 'rm -rf "$STAGE_DIR"' EXIT

PKG_ROOT="$STAGE_DIR/$PKG_NAME"
PAYLOAD_ROOT="$PKG_ROOT/files"

mkdir -p "$PKG_ROOT" "$PAYLOAD_ROOT"

# Install into files/, prefixed with /.local so the tree maps to ~/.local on extract.
DESTDIR="$PAYLOAD_ROOT/__prefix__" \
    cmake --install "$BUILD_DIR" --prefix "/.local"
mv "$PAYLOAD_ROOT/__prefix__/.local/"* "$PAYLOAD_ROOT/"
# The XDG autostart entry (pre-warm the daemon at login) installs under
# SYSCONFDIR, outside the ~/.local tree. Carry it in share/appgrid/;
# install.py puts it in the user's autostart directory.
# It is under /etc because the build's prefix is /usr (ci-build.sh sets it):
# with another prefix ECM's SYSCONFDIR turns relative, the entry would land
# inside ~/.local where nothing reads it - so a missing entry stops the
# package rather than ship without it.
AUTOSTART="$PAYLOAD_ROOT/__prefix__/etc/xdg/autostart/dev.xarbit.appgrid.autostart.desktop"
if [ ! -f "$AUTOSTART" ]; then
    echo "error: the autostart entry is not at $AUTOSTART (build prefix not /usr?)" >&2
    exit 1
fi
mkdir -p "$PAYLOAD_ROOT/share/appgrid"
mv "$AUTOSTART" "$PAYLOAD_ROOT/share/appgrid/"
# Anything else installed outside ~/.local would be lost here without a word.
LEFTOVER=$(find "$PAYLOAD_ROOT/__prefix__" -type f)
if [ -n "$LEFTOVER" ]; then
    echo "error: installed outside the ~/.local tree, not carried by the package:" >&2
    echo "$LEFTOVER" >&2
    exit 1
fi
rm -rf "$PAYLOAD_ROOT/__prefix__"

cp "$PROJECT_ROOT/packaging/universal/install.sh"   "$PKG_ROOT/"
cp "$PROJECT_ROOT/packaging/universal/install.py"   "$PKG_ROOT/"
cp "$PROJECT_ROOT/packaging/universal/uninstall.sh" "$PKG_ROOT/"
cp "$PROJECT_ROOT/packaging/universal/uninstall.py" "$PKG_ROOT/"
cp "$PROJECT_ROOT/packaging/universal/appgridrules.py" "$PKG_ROOT/"
cp "$PROJECT_ROOT/packaging/universal/distros.toml" "$PKG_ROOT/"
cp "$PROJECT_ROOT/packaging/universal/INSTALL.TXT"  "$PKG_ROOT/"
# The licences of what it carries: the code (GPL-2.0-or-later) and the icons
# (CC0-1.0, REUSE.toml). A tarball has no system licence directory to rely
# on, as a distro package does (review 2026-12-14, G3-DS).
cp "$PROJECT_ROOT/LICENSE" "$PKG_ROOT/"
mkdir -p "$PKG_ROOT/LICENSES"
cp "$PROJECT_ROOT/LICENSES/GPL-2.0-or-later.txt" "$PROJECT_ROOT/LICENSES/CC0-1.0.txt" "$PKG_ROOT/LICENSES/"
chmod +x "$PKG_ROOT/install.sh" "$PKG_ROOT/install.py" \
         "$PKG_ROOT/uninstall.sh" "$PKG_ROOT/uninstall.py"

# install.py reads this to detect upgrade / reinstall / downgrade.
echo "$VERSION" > "$PKG_ROOT/VERSION"

# Per-package README explaining what's in this tarball.
cat > "$PKG_ROOT/README.md" <<EOF
# AppGrid universal package — $VERSION ($ARCH)

Drop-in package for immutable distros (KDE Linux / Banana) and anyone who
prefers a user-local install over a system package.

See [\`INSTALL.TXT\`](./INSTALL.TXT) for the full step-by-step guide,
upgrade/uninstall notes, and troubleshooting.

## Install

\`\`\`
./install.sh
\`\`\`

Files land in \`~/.local/\`. Plasma loads them alongside system plasmoids;
no sudo required. The installer prints the per-distro command for any
missing runtime dependencies — it never installs OS packages itself.

Requires Python 3.11+ (uses the stdlib \`tomllib\` module to read
\`distros.toml\`). \`install.sh\` is a thin wrapper that gates on the
Python version; the real work lives in \`install.py\`.

## Uninstall

\`\`\`
./uninstall.sh
\`\`\`

Reads \`~/.local/share/appgrid/MANIFEST\` (written at install time) and
removes only the files it placed there.

## What's inside

- \`files/\` — the install payload (mirrors \`~/.local/\` layout)
- \`install.sh\` / \`uninstall.sh\` — Python-version-gated wrappers
- \`install.py\` / \`uninstall.py\` — the actual installer / uninstaller
- \`appgridrules.py\` — the paths and safety rules both share
- \`distros.toml\` — per-distro dependency declarations
- \`INSTALL.TXT\` — full installation guide (steps, upgrade,
  troubleshooting)
- \`SHA256SUMS\` — checksums of the payload, verified by install.py
- \`VERSION\` — version string baked at build time (read by install.py to
  detect upgrade vs. reinstall vs. downgrade of an existing install)
EOF

( cd "$PKG_ROOT" && \
    find files -type f -print0 | sort -z | xargs -0 sha256sum > SHA256SUMS )

TARBALL="$OUT_DIR/${PKG_NAME}.tar.gz"
# The packing is reproducible: the same files give the same tarball - fixed
# member order, owner and mtime (SOURCE_DATE_EPOCH: CI passes the commit
# time), no timestamp in gzip. The build is not: the Fedora image's
# compiler, Qt and KF move between runs, so a rebuild of a tag a month later
# has other binaries and another checksum (review 2026-12-15, G10-SO).
EPOCH="${SOURCE_DATE_EPOCH:-$(git -C "$(dirname "$0")" log -1 --format=%ct 2>/dev/null || date +%s)}"
( cd "$STAGE_DIR" && tar --sort=name --mtime="@$EPOCH" --owner=0 --group=0 --numeric-owner \
    --pax-option=exthdr.name=%d/PaxHeaders/%f,delete=atime,delete=ctime \
    -cf - "$PKG_NAME" | gzip -n -9 > "$TARBALL" )
( cd "$OUT_DIR" && sha256sum "${PKG_NAME}.tar.gz" > "${PKG_NAME}.tar.gz.sha256" )

echo "Built: $TARBALL"
echo "       $(cat "$OUT_DIR/${PKG_NAME}.tar.gz.sha256")"
