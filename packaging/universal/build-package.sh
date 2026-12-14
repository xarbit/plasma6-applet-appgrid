#!/usr/bin/env bash
# SPDX-FileCopyrightText: 2026 AppGrid Contributors
# SPDX-License-Identifier: GPL-2.0-or-later
#
# Builds the universal package tarball:
#   appgrid-universal-<version>-<arch>.tar.gz
#
# The tarball carries one payload per libPlasma SONAME (files-plasma7/ for
# Plasma 6.7, files-plasma8/ for 6.8+; Plasma 6.0-6.6 is SONAME 6, not covered); install.py installs the one the
# system can load (#217). Each payload is built in its own container, so
# packaging is two steps, run from the project root:
#
#   stage: install a built tree (cmake -B build ...) into a payload dir whose
#          basename is plasma<N>; run where the tree was built (needs cmake).
#   pack:  combine staged payloads into the tarball (needs tar/sha256sum).
#
# Usage:
#   packaging/universal/build-package.sh stage <build-dir> <stage-dir>/plasma<N>
#   packaging/universal/build-package.sh pack <version> <arch> <out-dir> <stage-dir>/plasma<N>...

set -eu

usage() {
    echo "usage: $0 stage <build-dir> <stage-dir>/plasma<N>" >&2
    echo "       $0 pack <version> <arch> <out-dir> <stage-dir>/plasma<N>..." >&2
    exit 2
}

[ "$#" -ge 1 ] || usage
MODE="$1"
shift

if [ "$MODE" = stage ]; then
    [ "$#" -eq 2 ] || usage
    BUILD_DIR="$1"
    PAYLOAD_ROOT="$2"
    case "$(basename "$PAYLOAD_ROOT")" in plasma[0-9]*) ;; *) usage ;; esac
    rm -rf "$PAYLOAD_ROOT"
    mkdir -p "$PAYLOAD_ROOT"
    # Install prefixed with /.local so the tree maps to ~/.local on extract.
    DESTDIR="$PAYLOAD_ROOT/__prefix__" \
        cmake --install "$BUILD_DIR" --prefix "/.local"
    mv "$PAYLOAD_ROOT/__prefix__/.local/"* "$PAYLOAD_ROOT/"
    rm -rf "$PAYLOAD_ROOT/__prefix__"
    echo "Staged: $PAYLOAD_ROOT"
    exit 0
fi

[ "$MODE" = pack ] && [ "$#" -ge 4 ] || usage
VERSION="$1"
ARCH="$2"
OUT_DIR="$3"
shift 3

# Resolve to absolute paths so we can cd around freely later.
mkdir -p "$OUT_DIR"
OUT_DIR="$(cd "$OUT_DIR" && pwd)"
PROJECT_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
PKG_NAME="appgrid-universal-${VERSION}-${ARCH}"
STAGE_DIR=$(mktemp -d)
trap 'rm -rf "$STAGE_DIR"' EXIT

PKG_ROOT="$STAGE_DIR/$PKG_NAME"
mkdir -p "$PKG_ROOT"

for staged in "$@"; do
    variant="$(basename "$staged")"
    case "$variant" in plasma[0-9]*) ;; *) usage ;; esac
    [ -d "$staged" ] || { echo "missing staged payload: $staged" >&2; exit 1; }
    cp -R "$staged" "$PKG_ROOT/files-$variant"
done

cp "$PROJECT_ROOT/packaging/universal/install.sh"   "$PKG_ROOT/"
cp "$PROJECT_ROOT/packaging/universal/install.py"   "$PKG_ROOT/"
cp "$PROJECT_ROOT/packaging/universal/uninstall.sh" "$PKG_ROOT/"
cp "$PROJECT_ROOT/packaging/universal/uninstall.py" "$PKG_ROOT/"
cp "$PROJECT_ROOT/packaging/universal/distros.toml" "$PKG_ROOT/"
cp "$PROJECT_ROOT/packaging/universal/INSTALL.TXT"  "$PKG_ROOT/"
# The licences of what it carries: the code (GPL-2.0-or-later) and the icons
# (CC0-1.0, REUSE.toml). A tarball has no system licence directory to rely
# on, as a distro package does.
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

- \`files-plasma<N>/\` — the install payloads (mirror the \`~/.local/\` layout),
  one per libPlasma SONAME; \`install.sh\` picks the one this system loads
- \`install.sh\` / \`uninstall.sh\` — Python-version-gated wrappers
- \`install.py\` / \`uninstall.py\` — the actual installer / uninstaller
- \`distros.toml\` — per-distro dependency declarations
- \`INSTALL.TXT\` — full installation guide (steps, upgrade,
  troubleshooting)
- \`MANIFEST\` — list of payload files
- \`SHA256SUMS\` — checksums of the payload, verified by install.py
- \`VERSION\` — version string baked at build time (read by install.py to
  detect upgrade vs. reinstall vs. downgrade of an existing install)
EOF

( cd "$PKG_ROOT" && find files-plasma* -type f | sort ) > "$PKG_ROOT/MANIFEST"
( cd "$PKG_ROOT" && \
    find files-plasma* -type f -print0 | sort -z | xargs -0 sha256sum > SHA256SUMS )

TARBALL="$OUT_DIR/${PKG_NAME}.tar.gz"
( cd "$STAGE_DIR" && tar -czf "$TARBALL" "$PKG_NAME" )
( cd "$OUT_DIR" && sha256sum "${PKG_NAME}.tar.gz" > "${PKG_NAME}.tar.gz.sha256" )

echo "Built: $TARBALL"
echo "       $(cat "$OUT_DIR/${PKG_NAME}.tar.gz.sha256")"
