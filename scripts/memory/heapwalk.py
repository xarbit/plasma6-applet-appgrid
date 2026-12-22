#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 AppGrid Contributors
# SPDX-License-Identifier: GPL-2.0-or-later
"""Who holds the freed memory a process cannot give back, from a heap walk.

Usage: heapwalk.py <walk file> [lines]

The walk (the probe's "walk" command) lists each malloc heap's pages and
chunks. A page stays in memory while one chunk on it is in use: this says how
much is freed but held that way, on pages under half used, and which chunks
hold it - by class where a chunk starts with a vtable, by its text where it is
a QString, and by its callers where alloctrack.so was preloaded.
"""
import bisect
import collections
import json
import re
import subprocess
import sys
from pathlib import Path

PAGE = 4096


def load(path):
    regions, chunks = [], []
    for line in open(path, errors="replace"):
        f = line.split()
        if f[0] == "R":
            regions.append((int(f[1], 16), f[2], f[3] if len(f) > 3 else ""))
        elif f[0] in "UF":
            callers = [int(x, 16) for x in f[4][1:].split(",") if x] if len(f) > 4 else []
            chunks.append((int(f[1], 16), int(f[2]), f[0] == "U", f[3], callers))
    return regions, chunks


def kind(what, size):
    if what.startswith("_ZTV"):
        name = subprocess.run(["c++filt", what], capture_output=True, text=True).stdout.strip()
        return "class " + name.replace("vtable for ", "")
    if what.startswith("~"):
        data = bytes.fromhex(what[1:])[16:]
        text = data.decode("utf-16-le", "replace").split("\x00")[0]
        if len(text) >= 3 and all(c.isprintable() and c != "\ufffd" for c in text):
            return "QString"
    bucket = next(f"<= {b} B" for b in (64, 128, 272, 4096, 1 << 62) if size <= b)
    return "no class, " + bucket.replace("4611686018427387904", "more")


def symbolizer(maps_path):
    maps = []
    for line in open(maps_path):
        m = re.match(r"^([0-9a-f]+)-([0-9a-f]+) \S+ ([0-9a-f]+) \S+ \S+\s*(/.*)$", line)
        if m:
            maps.append((int(m[1], 16), int(m[2], 16), int(m[3], 16), m[4].strip()))
    maps.sort()
    starts = [m[0] for m in maps]

    def resolve(addresses):
        by_module = collections.defaultdict(list)
        for a in addresses:
            i = bisect.bisect(starts, a) - 1
            if i >= 0 and a < maps[i][1]:
                by_module[maps[i][3]].append((a, a - maps[i][0] + maps[i][2]))
        names = {}
        for module, pairs in by_module.items():
            out = subprocess.run(["llvm-symbolizer", "--obj=" + module, "--demangle", "--no-inlines", "--output-style=JSON"],
                                 input="\n".join(hex(o - 1) for _, o in pairs), capture_output=True, text=True).stdout.splitlines()
            library = Path(module).name.split(".so")[0].removeprefix("lib")
            for (a, _), line in zip(pairs, out):
                try:
                    function = (json.loads(line).get("Symbol") or [{}])[0].get("FunctionName") or "?"
                except ValueError:
                    function = "?"
                names[a] = library + "!" + re.sub(r"\(.*", "", function)[-90:]
        return names
    return resolve


# Frames that say nothing of who wanted the memory: the allocator, containers.
PLUMBING = re.compile(r"^(c|stdc\+\+)!|^Qt6Core!(QArrayData|QtPrivate|QString|QByteArray|QHash|QList|QMap|QArrayDataPointer|"
                      r"QTypedArrayData|QObjectPrivate|QMetaObject|QVariant|QMetaType|QBasic|QObject::connect|q_|QUtf8|QLatin)|!\?$")


def main():
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    lines = int(sys.argv[2]) if len(sys.argv) > 2 else 20
    regions, chunks = load(sys.argv[1])
    resolve = symbolizer(sys.argv[1] + ".maps")
    all_callers = set()
    for name_index, (base, resident, name) in enumerate(regions):
        pages = len(resident)
        used = [0] * pages
        starts = collections.defaultdict(list)
        for address, size, in_use, what, callers in chunks:
            if not in_use or not base <= address < base + pages * PAGE:
                continue
            s, e = address, address + size
            while s < e:
                page = (s - base) // PAGE
                if page >= pages:
                    break
                end = base + (page + 1) * PAGE
                used[page] += min(e, end) - s
                if s == address:
                    starts[page].append((what, size, tuple(callers)))
                s = end
        in_memory = [i for i in range(pages) if resident[i] == "1"]
        held = sum(PAGE - min(used[i], PAGE) for i in in_memory)
        print(f"[{name} heap] in memory {len(in_memory) * PAGE / 2**20:.1f} MB, in use "
              f"{sum(min(used[i], PAGE) for i in in_memory) / 2**20:.1f}, freed but held {held / 2**20:.1f}")
        by_kind, by_caller = collections.Counter(), collections.Counter()
        sparse = 0
        for i in in_memory:
            if used[i] >= PAGE / 2 or not starts[i]:
                continue
            free = PAGE - used[i]
            sparse += free
            for what, size, callers in starts[i]:
                by_kind[kind(what, size)] += free / len(starts[i])
                if callers:
                    by_caller[callers] += free / len(starts[i])
                    all_callers.update(callers)
        print(f"  held on pages under half used: {sparse / 2**20:.1f} MB, by what holds them:")
        for k, v in by_kind.most_common(lines):
            print(f"    {v / 2**20:6.2f} MB  {k}")
        if by_caller:
            names = resolve(all_callers)
            sites = collections.Counter()
            for callers, v in by_caller.items():
                frames = [names.get(a, "?") for a in callers]
                kept = [f for f in frames if not PLUMBING.search(f)]
                sites[" < ".join(kept[:3]) or " < ".join(frames[:2])] += v
            print("  by caller:")
            for k, v in sites.most_common(lines):
                print(f"    {v / 2**20:6.2f} MB  {k[:200]}")


if __name__ == "__main__":
    main()
