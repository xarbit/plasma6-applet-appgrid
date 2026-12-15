#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 AppGrid Contributors
# SPDX-License-Identifier: GPL-2.0-or-later
"""The metainfo lists the newest release the changelog has.

Discover shows the metainfo's release list; on main it stopped at 1.9.2
while five more shipped (review 2026-12-14 second round, G13-DS). The two
files are kept by hand on two branches, so this keeps them from drifting.

Usage: check_release_list.py <source dir>
"""
import re
import sys
import xml.etree.ElementTree as ET
from pathlib import Path


def version_key(version):
    return tuple(int(part) for part in version.split("."))


def main(root):
    changelog = (root / "CHANGELOG.md").read_text(encoding="utf-8")
    released = re.findall(r"^## \[(\d+\.\d+\.\d+)\]", changelog, re.M)
    if not released:
        print("no release headings in CHANGELOG.md")
        return 1
    newest = max(released, key=version_key)
    listed = {r.get("version") for r in ET.parse(root / "dev.xarbit.appgrid.metainfo.xml").getroot().iter("release")}
    if newest not in listed:
        print(f"dev.xarbit.appgrid.metainfo.xml has no <release version=\"{newest}\">, the newest in CHANGELOG.md")
        return 1
    print(f"ok: {newest} listed")
    return 0


if __name__ == "__main__":
    sys.exit(main(Path(sys.argv[1])))
