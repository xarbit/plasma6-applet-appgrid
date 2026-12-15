#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 AppGrid Contributors
# SPDX-License-Identifier: GPL-2.0-or-later
"""Check that every packaging recipe lists exactly the dependencies
packaging/deps.toml gives it (review 2026-12-14, R2-DS (G)).

    scripts/check_deps.py [SOURCE_DIR]

Exits 1 and names each package a recipe lacks or has in excess.
"""
import pathlib
import re
import sys
import tomllib

root = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else pathlib.Path(__file__).resolve().parent.parent)
table = tomllib.loads((root / "packaging/deps.toml").read_text())


def wanted(key):
    return {c[key] for c in table.values() if key in c}


def pkgbuild_array(text, name):
    m = re.search(r"^" + name + r"=\((.*?)^\)", text, re.S | re.M)
    return set(re.findall(r"'([^']+)'", m.group(1))) if m else set()


def deb_field(text, name):
    m = re.search(r"^" + name + r":(.*?)^\S", text + "\nEnd:", re.S | re.M)
    items = {x.strip() for x in m.group(1).split(",")} if m else set()
    # ${shlibs:Depends} and the like are debhelper's, not ours.
    return {x for x in items if x and not x.startswith("${")}


def rpm_field(text, name):
    return {x.strip() for x in re.findall(r"^" + name + r":\s*(.+)$", text, re.M)}


def dnf_install(text):
    """The packages of the `dnf install` command, over its continuation lines."""
    m = re.search(r"dnf install -y \\\n(.*?)(?<!\\)\n", text, re.S)
    return {x for x in m.group(1).replace("\\", " ").split() if not x.startswith("-")} if m else set()


def nix_list(text, name):
    """The attributes of a Nix list `name = [ ... ];`, without comments or
    the kdePackages. prefix."""
    m = re.search(r"^\s*" + name + r"\s*=[^\[]*\[(.*?)\];", text, re.S | re.M)
    if not m:
        return set()
    body = re.sub(r"#.*", "", m.group(1))
    return {x.removeprefix("kdePackages.") for x in body.split()}


checks = []
for recipe in ["PKGBUILD", "packaging/aur/PKGBUILD.in", "packaging/aur/PKGBUILD-rc.in", "packaging/aur/PKGBUILD-git.in"]:
    text = (root / recipe).read_text()
    checks.append((recipe, "depends", pkgbuild_array(text, "depends"), wanted("arch")))
    make = wanted("arch-make")
    if recipe.endswith("-git.in"):
        make |= {"git"}  # it builds from a git checkout
    checks.append((recipe, "makedepends", pkgbuild_array(text, "makedepends"), make))
spec = (root / "packaging/rpm/appgrid.spec.in").read_text()
checks.append(("appgrid.spec.in", "BuildRequires", rpm_field(spec, "BuildRequires"), wanted("rpm")))
checks.append(("appgrid.spec.in", "Requires", rpm_field(spec, "Requires"), wanted("rpm-run")))
control = (root / "packaging/deb/debian/control").read_text()
checks.append(("debian/control", "Build-Depends", deb_field(control, "Build-Depends"), wanted("deb")))
checks.append(("debian/control", "Depends", deb_field(control, "Depends"), wanted("deb-run")))
ci = (root / "packaging/universal/ci-build.sh").read_text()
checks.append(("ci-build.sh", "dnf install", dnf_install(ci), wanted("ci")))
nix = (root / "packaging/nix/package.nix").read_text()
checks.append(("package.nix", "buildInputs", nix_list(nix, "buildInputs"), wanted("nix")))
checks.append(("package.nix", "nativeBuildInputs", nix_list(nix, "nativeBuildInputs"), wanted("nix-native")))

failed = False
for recipe, field, have, want in checks:
    for missing in sorted(want - have):
        print(f"{recipe} {field}: lacks {missing!r} (packaging/deps.toml)")
        failed = True
    for extra in sorted(have - want):
        print(f"{recipe} {field}: lists {extra!r}, which packaging/deps.toml does not give it")
        failed = True
sys.exit(1 if failed else 0)
