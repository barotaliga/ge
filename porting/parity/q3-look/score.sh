#!/usr/bin/env bash
# Copyright (C) 2026 the gameengine2 authors (GPL-2.0-or-later)
#
# OURS HELD TO THE ORIGINAL'S PICTURES, EVERY VIEW OF A LIST (a working-area tool,
# porting/README.md): the `q3-look` lab run once a map over shots.sh's folder, each view's share
# of pixels within 4 levels of the original's frame printed as a table, worst first.
#
#   porting/parity/q3-look/score.sh <labs binary> <install> <views> <shots folder> [out folder]
#
# <install> holds baseq3 with the player's packs; <views> is scenes.mjs's output; the lab's own
# pictures (the game's frame, ours, where they part) land in `previews/q3-look` as it runs, and
# with an out folder each map's are kept there under the map's name.
set -euo pipefail
[ $# -ge 4 ] || { echo "score.sh: usage: score.sh <labs binary> <install> <views> <shots folder> [out folder]; next: pass the four" >&2; exit 2; }
labs="$1"; install="$2"; views="$3"; shots="$4"; keep="${5:-}"
[ -x "$labs" ] || { echo "score.sh: $labs is not built; next: cmake --build build/debug --target labs" >&2; exit 2; }
[ -s "$views" ] || { echo "score.sh: $views lists no view; next: node $(dirname "$0")/scenes.mjs <packs folder> > $views" >&2; exit 2; }
table="$(mktemp)"
for map in $(awk '{print $2}' "$views" | sort -u); do
  per=$(awk -v m="$map" '$2 == m' "$views" | wc -l)
  ASAN_OPTIONS=detect_leaks=0 "$labs" q3-look --basedir="$install" --map="$map" --orig="$shots" \
    --views="$per" 2>&1 | awk '$1 ~ /-[0-9]+\.within-4$/ {sub(/\.within-4$/, "", $1); print $2, $1}' >> "$table" ||
    echo "0 $map-failed" >> "$table"
  if [ -n "$keep" ]; then
    mkdir -p "$keep/$map"
    cp previews/q3-look/"$map"-*.png "$keep/$map/" 2> /dev/null || true
  fi
done
sort -n "$table" | awk '{printf "%-18s %8.3f %%\n", $2, $1; n++; s += $1; if ($1 < 95) low++} END {printf "views %d, mean %.3f %%, under 95 %%: %d\n", n, s / n, low + 0}'
