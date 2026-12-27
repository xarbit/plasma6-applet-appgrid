#!/bin/bash
# SPDX-FileCopyrightText: 2026 AppGrid Contributors
# SPDX-License-Identifier: GPL-2.0-or-later
#
# One animated WebP from a few shots: each stays a while, then fades into
# the next, the last back into the first - the README's picture at the top
# (the launcher in the middle, on the panel, compact).
#
#   scripts/playground/hero.sh <out.webp> <shot> <shot> [shot...]
#
# Shots: what showcase.py made (PNG or WebP), all of one size. Needs
# ImageMagick (magick). HERO_WIDTH (1600), HERO_HOLD (3 s), HERO_FADE (0.4 s)
# and HERO_QUALITY (85) change it.

set -euo pipefail
out=${1:?usage: hero.sh <out.webp> <shot> <shot> [shot...]}
shift
[ $# -ge 2 ] || { echo "hero.sh: at least two shots" >&2; exit 1; }
width=${HERO_WIDTH:-1600}
hold=${HERO_HOLD:-3}
fade=${HERO_FADE:-0.4}
quality=${HERO_QUALITY:-85}
steps=7 # pictures between two shots

work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT

shots=()
for shot in "$@"; do
    n=${#shots[@]}
    magick "$shot" -resize "${width}x" "$work/shot-$n.png"
    shots+=("$work/shot-$n.png")
done

# Delays in hundredths of a second.
hold_cs=$(awk -v s="$hold" 'BEGIN { printf "%d", s * 100 }')
step_cs=$(awk -v s="$fade" -v n="$steps" 'BEGIN { printf "%d", s * 100 / (n + 1) }')
[ "$step_cs" -ge 1 ] || step_cs=1

# Each shot held, then the pictures fading to the next (not the next itself:
# it comes, held, as the next one round).
frames=()
for i in "${!shots[@]}"; do
    next=$(((i + 1) % ${#shots[@]}))
    frames+=(\( "${shots[$i]}" -set delay "$hold_cs" \))
    frames+=(\( "${shots[$i]}" "${shots[$next]}" -morph "$steps" -delete 0,-1 -set delay "$step_cs" \))
done
magick "${frames[@]}" -loop 0 -quality "$quality" "$out"
echo "$out: $(magick identify "$out" | wc -l) pictures, $(du -k "$out" | cut -f1) KB"
