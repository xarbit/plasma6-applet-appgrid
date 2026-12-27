#!/bin/bash
# SPDX-FileCopyrightText: 2026 AppGrid Contributors
# SPDX-License-Identifier: GPL-2.0-or-later
#
# GitHub's social preview (Settings → General → Social preview, uploaded by
# hand): the light shot left, the dark one right, split on a slant through
# the launcher; the logo beside the name, and a line, on the left.
#
#   scripts/playground/social-preview.sh <out.png> <light shot> <dark shot>
#
# Shots: the same full-screen 16:9 shot in each theme, the launcher in the
# middle, as showcase.py makes them (full/launcher-01-all-apps.webp). The
# result is 1280x640, GitHub's size; GitHub's topic pages crop about 80 px
# off its top and bottom, so all of it stays between. Needs ImageMagick
# (magick, with Pango) and Noto Sans.

set -euo pipefail
out=${1:?usage: social-preview.sh <out.png> <light shot> <dark shot>}
light=${2:?usage: social-preview.sh <out.png> <light shot> <dark shot>}
dark=${3:?usage: social-preview.sh <out.png> <light shot> <dark shot>}
here=$(cd "$(dirname "$0")" && pwd)
logo=$here/../../images/appgrid-logo.svg
bold=/usr/share/fonts/noto/NotoSans-Bold.ttf
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT

# The launcher moved right (its middle at x 862), the screen's edge
# mirrored in where the shot ends.
frame() {
    magick "$1" -resize 1280x720 -virtual-pixel Mirror -distort SRT '0,0 1 0 222,0' -crop 1280x640+0+40 +repage "$2"
}
frame "$light" "$tmp/light.png"
frame "$dark" "$tmp/dark.png"

# Dark right of a line from (960,0) to (760,640), a thin bright seam on it.
magick -size 1280x640 xc:black -fill white -draw "polygon 960,0 1280,0 1280,640 760,640" "$tmp/mask.png"
magick "$tmp/light.png" "$tmp/dark.png" "$tmp/mask.png" -composite \
    -stroke 'rgba(255,255,255,0.85)' -strokewidth 3 -draw "line 960,0 760,640" "$tmp/base.png"

# Room for the words: the left fades to white.
magick -size 640x640 gradient:'rgba(255,255,255,0.88)-rgba(255,255,255,0)' -rotate -90 "$tmp/fade.png"
# The logo and the name on one middle line.
magick -background none -density 384 "$logo" -resize 64x64 \
    \( -density 72 -background none -font "$bold" -fill '#232629' -pointsize 48 label:'AppGrid' -trim +repage \) \
    -size 16x1 xc:none -swap -1,-2 -gravity center -background none +append "$tmp/brand.png"
# KDE's marks with a small raised ®.
magick -background none -density 72 \
    pango:'<span font="Noto Sans 30" foreground="#31363b">An app launcher for KDE<span size="50%" rise="12pt">®</span> Plasma<span size="50%" rise="12pt">®</span></span>' \
    "$tmp/line.png"

magick "$tmp/base.png" "$tmp/fade.png" -gravity west -composite \
    "$tmp/brand.png" -gravity northwest -geometry +64+222 -composite -font "$bold" \
    "$tmp/line.png" -geometry +66+316 -composite \
    -fill '#3daee9' -pointsize 22 -annotate +66+382 'Plasma 6.8+  ·  Wayland  ·  Free software' \
    -strip "$out"
