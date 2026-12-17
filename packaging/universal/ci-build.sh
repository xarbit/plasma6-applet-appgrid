#!/usr/bin/env bash
# SPDX-FileCopyrightText: 2026 AppGrid Contributors
# SPDX-License-Identifier: GPL-2.0-or-later
#
# Builds the universal package inside a Fedora container: the one recipe the
# CI build (build.yml) and the release (release.yml) both run, so they cannot
# drift apart. Expects the repository at /workspace and APP_VERSION,
# BUILD_TYPE and ARCH in the environment; writes the tarball to out/.
#
# Fedora 44 (Plasma 6.8, Qt 6.11) is the image: the oldest Qt Plasma 6.8
# allows. A Qt module refuses to load on a Qt older than the one it was built
# against (qt_version_tag), so a newer base would not load everywhere.
set -euo pipefail

dnf clean all
dnf makecache --refresh
dnf install -y \
    cmake extra-cmake-modules gcc-c++ make \
    qt6-qtbase-devel qt6-qtdeclarative-devel \
    libplasma-devel kf6-kpackage-devel kf6-kio-devel \
    kf6-kconfig-devel kf6-kservice-devel kf6-ki18n-devel kf6-kcoreaddons-devel \
    kf6-kiconthemes-devel kf6-ksvg-devel \
    kf6-kwindowsystem-devel kf6-krunner-devel layer-shell-qt-devel \
    plasma-activities-devel plasma-activities-stats-devel \
    plasma-workspace-devel \
    appstream-qt-devel \
    gettext
test -f /usr/lib64/cmake/Qt6/Qt6Config.cmake \
    || { echo "ERROR: qt6-qtbase-devel install incomplete"; rpm -V qt6-qtbase-devel; exit 1; }

cd /workspace
# The plugins go to lib/qt6/plugins: Fedora's ECM defaults to lib64, but the
# universal env script puts only ~/.local/lib/qt6/plugins on QT_PLUGIN_PATH.
# The "universal" preset in CMakePresets.json says the same, for a local
# build (review 2026-12-14, G1-GLM).
# The prefix /usr, said, not left to ECM's default: build-package.sh finds
# the autostart entry under /etc, where ECM puts SYSCONFDIR only for /usr.
cmake -B build -DCMAKE_BUILD_TYPE="$BUILD_TYPE" \
    -DCMAKE_INSTALL_PREFIX=/usr \
    -DAPPGRID_UNIVERSAL_BUILD=ON \
    -DQt6_DIR=/usr/lib64/cmake/Qt6 \
    -DCMAKE_PREFIX_PATH=/usr/lib64/cmake \
    -DKDE_INSTALL_QTPLUGINDIR=lib/qt6/plugins \
    -DAPPGRID_VERSION_OVERRIDE="$APP_VERSION"
cmake --build build -j"$(nproc)"
# The daemon must load where Qt is built with -mno-direct-extern-access
# (Arch) and not crash where it is not: a PIE with no copy relocation
# (cmake/AppGridTargets.cmake).
if ! readelf -h build/bin/appgrid | grep -q 'DYN'; then
    echo "::error::appgrid is not a position-independent executable" >&2
    exit 1
fi
if readelf -rW build/bin/appgrid | grep -q '_COPY'; then
    echo "::error::appgrid has copy relocations:" >&2
    readelf -rW build/bin/appgrid | grep '_COPY' >&2
    exit 1
fi
mkdir -p out
bash packaging/universal/build-package.sh "$APP_VERSION" "$ARCH" build out
