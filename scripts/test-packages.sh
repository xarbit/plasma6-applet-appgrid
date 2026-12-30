#!/bin/bash
# SPDX-FileCopyrightText: 2026 AppGrid Contributors
# SPDX-License-Identifier: GPL-2.0-or-later
#
# Build the distro packages in throwaway podman containers, the way CI and
# the package services build them - before a push, not after a failed COPR
# or PPA build.
#
#   scripts/test-packages.sh [TARGET...]
#
# Targets (default: arch fedora-44 fedora-45 - the distros with Plasma 6.8,
# which 2.0 needs; Debian and Ubuntu do not have it yet, sid had 6.7.4 on
# 2026-12-14, so their builds stop at libplasma-dev (>= 6.8)):
#   arch          makepkg the local PKGBUILD, then namcap the PKGBUILD and
#                 the package
#   fedora-NN     rpmbuild appgrid.spec.in (dnf builddep for its deps)
#   fedora-rawhide
#   debian-sid    dpkg-buildpackage packaging/deb/debian (mk-build-deps),
#                 once Debian has Plasma 6.8
#   ubuntu-NN.NN  the same, on that Ubuntu (2.0 needs Plasma 6.8)
#
# Each builds what is committed (git archive HEAD), never the working tree,
# and leaves the log and the packages in build-packages/<target>/. Package
# caches live in podman volumes (appgrid-cache-*), so a second run downloads
# little; remove them with `podman volume rm`.
set -euo pipefail

root=$(cd "$(dirname "$0")/.." && pwd)
out="$root/build-packages"
version=$(sh "$root/scripts/version.sh" "$root")
targets=("$@")
[ ${#targets[@]} -gt 0 ] || targets=(arch fedora-44 fedora-45)

command -v podman >/dev/null || { echo "podman not found" >&2; exit 1; }
mkdir -p "$out"

# The committed tree, as the package services get it.
archive="$out/source.tar"
git -C "$root" archive --format=tar --prefix=appgrid/ -o "$archive" HEAD

run_arch() {
    podman run --rm \
        -v "$archive:/source.tar:ro,Z" -v "$1:/out:Z" \
        -v appgrid-cache-pacman:/var/cache/pacman/pkg \
        docker.io/library/archlinux:latest bash -euo pipefail -c '
pacman -Syu --noconfirm --needed base-devel git namcap sudo >/dev/null
useradd -m builder
echo "builder ALL=(ALL) NOPASSWD: ALL" > /etc/sudoers.d/builder
tar -xf /source.tar -C /home/builder
chown -R builder: /home/builder/appgrid
cd /home/builder/appgrid
sudo -u builder makepkg -s --noconfirm
echo "== namcap PKGBUILD"
namcap PKGBUILD || true
echo "== namcap package"
namcap ./*.pkg.tar.zst || true
cp ./*.pkg.tar.zst /out/'
}

run_fedora() {
    podman run --rm \
        -v "$archive:/source.tar:ro,Z" -v "$1:/out:Z" \
        -v "appgrid-cache-dnf-$2:/var/cache/libdnf5" \
        -e APP_VERSION="$version" -e PKG_VERSION="$version" \
        "registry.fedoraproject.org/fedora:$2" bash -euo pipefail -c '
dnf install -y --setopt=install_weak_deps=False --setopt=keepcache=1 \
    rpm-build dnf-plugins-core gettext tar gzip >/dev/null
mkdir -p /build && cd /build
tar -xf /source.tar
mv appgrid "plasma-appgrid-$PKG_VERSION"
tar -czf "plasma-appgrid-$PKG_VERSION.tar.gz" "plasma-appgrid-$PKG_VERSION"
export CHANGELOG_DATE="$(date "+%a %b %d %Y")"
envsubst "\$APP_VERSION \$PKG_VERSION \$CHANGELOG_DATE" \
    < "plasma-appgrid-$PKG_VERSION/packaging/rpm/appgrid.spec.in" > appgrid.spec
dnf builddep -y --setopt=keepcache=1 appgrid.spec >/dev/null
rpmbuild -bb appgrid.spec --define "_sourcedir $PWD" --define "_rpmdir /out"'
}

run_debian() {
    podman run --rm \
        -v "$archive:/source.tar:ro,Z" -v "$1:/out:Z" \
        -v "appgrid-cache-apt-$2-$3:/var/cache/apt/archives" \
        -e DEB_VERSION="$version" -e DEBEMAIL=test@localhost -e DEBFULLNAME="AppGrid package test" \
        -e DEBIAN_FRONTEND=noninteractive \
        "docker.io/library/$2:$3" bash -euo pipefail -c '
rm -f /etc/apt/apt.conf.d/docker-clean
apt-get update >/dev/null
apt-get install -y --no-install-recommends build-essential devscripts equivs >/dev/null
mkdir -p /build && cd /build
tar -xf /source.tar && cd appgrid
mv packaging/deb/debian debian
dch --create --package plasma-appgrid --newversion "$DEB_VERSION" \
    --distribution unstable --force-distribution "Package test build."
mk-build-deps -i -r -t "apt-get -y --no-install-recommends" debian/control
dpkg-buildpackage -b -us -uc
cp ../*.deb /out/'
}

failed=()
for target in "${targets[@]}"; do
    dir="$out/$target"
    # The target names a folder that is emptied: known ones only, and none
    # that leaves $out.
    case "$target" in
        */* | *..*) echo "unknown target: $target" >&2; failed+=("$target"); continue ;;
        arch)       runner=(run_arch "$dir") ;;
        fedora-*)   runner=(run_fedora "$dir" "${target#fedora-}") ;;
        debian-*)   runner=(run_debian "$dir" debian "${target#debian-}") ;;
        ubuntu-*)   runner=(run_debian "$dir" ubuntu "${target#ubuntu-}") ;;
        *) echo "unknown target: $target" >&2; failed+=("$target"); continue ;;
    esac
    rm -rf "$dir" && mkdir -p "$dir"
    echo "=== $target (log: $dir/build.log)"
    if "${runner[@]}" > "$dir/build.log" 2>&1; then
        echo "    ok: $(cd "$dir" && find . -name '*.rpm' -o -name '*.deb' -o -name '*.pkg.tar.zst' | sed 's|^\./||' | tr '\n' ' ')"
    else
        echo "    FAILED - last lines:"
        tail -n 15 "$dir/build.log" | sed 's/^/    /'
        failed+=("$target")
    fi
done
rm -f "$archive"

if [ ${#failed[@]} -gt 0 ]; then
    echo "failed: ${failed[*]}"
    exit 1
fi
echo "all built: ${targets[*]}"
