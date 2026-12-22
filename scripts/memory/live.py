#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 AppGrid Contributors
# SPDX-License-Identifier: GPL-2.0-or-later
"""What went between two dumps of the live blocks, by caller.

Usage: live.py <before> <after> [lines]

The probe's "live" command writes each live block with its callers (with
alloctrack.so preloaded). Taken before and after something lets go - a view
its delegates ("drop") - this says what it held, and who made it.
"""
import collections
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from heapwalk import PLUMBING, symbolizer  # noqa: E402

FRAMES = 8
RECORD = struct.Struct(f"<{FRAMES + 2}Q")


def load(path):
    data = Path(path).read_bytes()
    blocks = {}
    for i in range(0, len(data) - RECORD.size + 1, RECORD.size):
        ptr, size, *frames = RECORD.unpack_from(data, i)
        blocks[ptr] = (size, tuple(f for f in frames if f))
    return blocks


def main():
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    lines = int(sys.argv[3]) if len(sys.argv) > 3 else 30
    before, after = load(sys.argv[1]), load(sys.argv[2])
    gone = {p: v for p, v in before.items() if p not in after or after[p] != v}
    total = sum(size for size, _ in gone.values())
    print(f"{len(gone)} blocks, {total / 1024:.0f} KB went")
    names = symbolizer(sys.argv[1] + ".maps")({f for _, frames in gone.values() for f in frames})
    sites, libraries = collections.Counter(), collections.Counter()
    for size, frames in gone.values():
        resolved = [names.get(f, "?") for f in frames]
        kept = [f for f in resolved if not PLUMBING.search(f)]
        sites[" < ".join(kept[:3]) or " < ".join(resolved[:2]) or "no callers"] += size
        libraries[(kept or resolved or ["?!?"])[0].split("!")[0]] += size
    print("by library:")
    for name, size in libraries.most_common(15):
        print(f"  {size / 1024:8.0f} KB  {name}")
    print("by caller:")
    for name, size in sites.most_common(lines):
        print(f"  {size / 1024:8.0f} KB  {name[:200]}")


if __name__ == "__main__":
    main()
