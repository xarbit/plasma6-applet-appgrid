#!/bin/bash
# SPDX-FileCopyrightText: 2026 AppGrid Contributors
# SPDX-License-Identifier: GPL-2.0-or-later
#
# An animated WebP of the launcher's part of a recording - a README tile
# (scripts/playground/storyboards/clips.toml records them):
#
#   scripts/playground/clip.sh <clip.mp4> <out.webp> [w:h:x:y]
#
# The part: the launcher window as KWin places it at scale 1, with a margin
# for its shadow and what opens beside it, unless given. Needs ffmpeg with libwebp.
# CLIP_START / CLIP_END (seconds, the opening and closing cut off),
# CLIP_SPEED (1, faster above), CLIP_FPS (15), CLIP_WIDTH (the widest it
# gets, 674) and CLIP_QUALITY (75) change it.

set -euo pipefail
in=${1:?usage: clip.sh <clip.mp4> <out.webp> [w:h:x:y]}
out=${2:?usage: clip.sh <clip.mp4> <out.webp> [w:h:x:y]}
# ponytail: a fixed box, the launcher's place at scale 1; pass one for a
# window that stands elsewhere or another scale.
box=${3:-750:716:585:182}
start=${CLIP_START:-0.6}
fps=${CLIP_FPS:-15}
width=${CLIP_WIDTH:-674}
quality=${CLIP_QUALITY:-75}
speed=${CLIP_SPEED:-1}

length=$(ffprobe -v error -show_entries format=duration -of csv=p=0 "$in")
end=${CLIP_END:-$(awk -v l="$length" 'BEGIN { printf "%.2f", l - 0.5 }')}

ffmpeg -nostdin -v error -y -ss "$start" -to "$end" -i "$in" \
    -vf "crop=$box,setpts=PTS/$speed,fps=$fps,scale='min($width,iw)':-2:flags=lanczos" \
    -c:v libwebp_anim -lossless 0 -quality "$quality" -compression_level 6 -loop 0 -an "$out"
echo "$out: $(du -k "$out" | cut -f1) KB, $(awk -v s="$start" -v e="$end" -v v="$speed" 'BEGIN { printf "%.1f", (e - s) / v }') s"
