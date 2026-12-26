#!/bin/bash
# SPDX-FileCopyrightText: 2026 AppGrid Contributors
# SPDX-License-Identifier: GPL-2.0-or-later
#
# Builds what plasma-appgrid-bin installs: AppGrid built on Arch the way
# the source package builds it (PKGBUILD.in: its dependencies, Arch's
# compiler flags, prefix /usr), as a plain /usr tree in
# out/appgrid-<version>-arch-x86_64.tar.zst. The release workflow runs it
# in an archlinux container:
#
#   docker run --rm -v "$PWD":/workspace -e APP_VERSION=2.0.0 \
#       archlinux:latest bash /workspace/packaging/aur/build-bin.sh

set -euo pipefail
cd /workspace
: "${APP_VERSION:?APP_VERSION is not set}"

# The source package's dependencies, read from its recipe: one list.
PKGVER="$APP_VERSION" SHA256=
# shellcheck source=packaging/aur/PKGBUILD.in
source packaging/aur/PKGBUILD.in
pacman -Syu --noconfirm --needed base-devel "${depends[@]}" "${makedepends[@]}"

# The flags makepkg would build with.
# shellcheck source=/dev/null
source /etc/makepkg.conf
export CFLAGS CXXFLAGS LDFLAGS

cmake -B build-bin -DCMAKE_BUILD_TYPE=None \
    -DCMAKE_INSTALL_PREFIX=/usr \
    -DAPPGRID_VERSION_OVERRIDE="$APP_VERSION"
cmake --build build-bin -j"$(nproc)"

STAGE="$PWD/build-bin/stage"
rm -rf "$STAGE"
DESTDIR="$STAGE/appgrid-$APP_VERSION" cmake --install build-bin
mkdir -p out
tar --sort=name --mtime="@${SOURCE_DATE_EPOCH:-0}" --owner=0 --group=0 --numeric-owner \
    -C "$STAGE" -cf - "appgrid-$APP_VERSION" | zstd -19 -q > "out/appgrid-$APP_VERSION-arch-x86_64.tar.zst"
ls -l out/
