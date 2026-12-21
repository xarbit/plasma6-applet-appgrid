#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 AppGrid Contributors
# SPDX-License-Identifier: GPL-2.0-or-later
"""What the daemon's memory went to, from the snapshots measure.sh took.

Usage: report.py <out dir>

One line per phase, in MB. PSS and its parts: heap (the main one), arenas
(the other threads' heaps), JS (QML's garbage-collected heap), files (libraries,
fonts, caches), other. After the bar, malloc's own view: in use, and freed but
held (address space: what was trimmed counts too), and the number of heaps.
"""
import re
import sys
import xml.etree.ElementTree as ET
from collections import Counter
from pathlib import Path

ARENA = 64 << 20  # a thread heap starts at a multiple of this
PARTS = ("heap", "arenas", "JS", "files", "other")
HEADER = re.compile(r"^([0-9a-f]+)-[0-9a-f]+ \S+ \S+ \S+ \S+\s*(.*)$")


def part_of(start: int, name: str) -> str:
    if name == "[heap]":
        return "heap"
    if "QtQml" in name:
        return "JS"
    if name.startswith("/") and "/dev/" not in name and "memfd" not in name:
        return "files"
    if not name and start % ARENA == 0:
        return "arenas"
    return "other"


def pss(smaps: Path) -> Counter:
    sums: Counter = Counter()
    part = "other"
    for line in smaps.read_text().splitlines():
        if header := HEADER.match(line):
            part = part_of(int(header[1], 16), header[2].strip())
        elif line.startswith("Pss:"):
            sums[part] += int(line.split()[1])
    return sums


def malloc(info: Path) -> tuple[int, int, int]:
    heaps = ET.parse(info).getroot().findall("heap")
    held = sum(int(h.find("system[@type='current']").get("size")) for h in heaps)
    free = sum(int(total.get("size")) for h in heaps for total in h.findall("total"))
    return held - free, free, len(heaps)


def main() -> None:
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    print(f"{'phase':16}{'PSS':>7}" + "".join(f"{p:>8}" for p in PARTS) + f" |{'in use':>8}{'free':>7}{'heaps':>6}")
    for smaps in sorted(Path(sys.argv[1]).glob("*.smaps")):
        sums = pss(smaps)
        used, free, heaps = malloc(smaps.with_suffix(".malloc"))
        print(f"{smaps.stem:16}{sum(sums.values()) / 1024:7.1f}" + "".join(f"{sums[p] / 1024:8.1f}" for p in PARTS)
              + f" |{used / 2**20:8.1f}{free / 2**20:7.1f}{heaps:6}")


if __name__ == "__main__":
    main()
