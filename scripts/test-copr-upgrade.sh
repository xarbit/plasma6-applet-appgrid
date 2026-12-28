#!/bin/bash
# SPDX-FileCopyrightText: 2026 AppGrid Contributors
# SPDX-License-Identifier: GPL-2.0-or-later
#
# Upgrade test against a published COPR project, in a throwaway podman
# container: install the build before the newest one, run dnf upgrade, and
# check that the newest one replaced it. Then a fresh install by the old
# package name, which has to bring plasma-appgrid.
#
#   scripts/test-copr-upgrade.sh [CHANNEL] [FEDORA]
#
# CHANNEL: dev (default), rc or stable. FEDORA: 44 (default), 45, rawhide.
# The COPR projects keep the old name plasma-applet-appgrid(-rc|-dev); the
# package in them is plasma-appgrid since 2.0, and Obsoletes the old name.
set -euo pipefail

channel=${1:-dev}
release=${2:-44}
case "$channel" in
    stable) project=scujas/plasma-applet-appgrid ;;
    rc | dev) project=scujas/plasma-applet-appgrid-$channel ;;
    *) echo "unknown channel: $channel" >&2; exit 1 ;;
esac
command -v podman >/dev/null || { echo "podman not found" >&2; exit 1; }

podman run --rm -e PROJECT="$project" \
    -v "appgrid-cache-dnf-$release:/var/cache/libdnf5" \
    "registry.fedoraproject.org/fedora:$release" bash -euo pipefail -c '
# dnf only shows its output when it fails: its progress bars ignore -q.
dnf() { local out; out=$(command dnf -y --setopt=install_weak_deps=False --setopt=keepcache=1 "$@" 2>&1) || { echo "$out" | tail -20; return 1; }; }
dnf install dnf-plugins-core
dnf copr enable "$PROJECT"
# By version, not by name: the old name sorts after the new one.
builds=$(command dnf repoquery -q --refresh --qf "%{evr} %{name}-%{evr}\n" plasma-appgrid plasma-applet-appgrid | sort -uV | cut -d" " -f2)
echo "== builds in $PROJECT:"; echo "$builds" | tail -5
[ "$(echo "$builds" | wc -l)" -ge 2 ] || { echo "need two builds to test an upgrade"; exit 1; }
old=$(echo "$builds" | tail -2 | head -1)
new=$(echo "$builds" | tail -1)
echo "== install $old"; dnf install "$old"
echo "== dnf upgrade"; dnf upgrade
after=$(rpm -qa --qf "%{name}-%{evr}\n" | grep appgrid)
echo "== installed: $after"
[ "$after" = "$new" ] || { echo "FAIL: expected $new"; exit 1; }
rpm -V plasma-appgrid
test -x /usr/bin/appgrid
echo "== fresh install by the old name"; dnf remove plasma-appgrid
dnf install plasma-applet-appgrid
fresh=$(rpm -qa --qf "%{name}-%{evr}\n" | grep appgrid)
echo "== installed: $fresh"
[ "$fresh" = "$new" ] || { echo "FAIL: expected $new"; exit 1; }
echo "== PASS"'
