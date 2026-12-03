#!/usr/bin/env bash
# Copyright (C) 2026 the gameengine2 authors (GPL-2.0-or-later)
#
# THE PATCH GRID CHECK (a working-area tool, porting/README.md): every curved patch of a set of
# maps cut into its drawn grid by Quake III Arena's own patch code (original.c), then run through
# the game's own stitching and shared-detail passes, and the same by genres/brush's (`brush
# grid`), each grid printed as text by both (its size, every line's level
# of detail, every vertex's place, coordinates, normal and colour, a float as its 32 bits) and the
# two texts held to each other.
#
#   porting/parity/q3-patches/run.sh <quake3 checkout> <map.bsp>...
#
# The checkout is the reference beside this one (porting/README.md names it); the maps are the
# player's own, unpacked from their packs to a scratch folder. Needs `brush` built (cmake --build
# build/debug --target brush; PRESET picks another). Prints a line a map and the totals, and exits
# 1 when any grid differs; the differing pair stays in the work folder (WORK, a temporary folder
# by default).
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
root="$(cd "$here/../../.." && pwd)"
[ $# -ge 2 ] || { echo "run.sh: usage: run.sh <quake3 checkout> <map.bsp>...; next: pass both" >&2; exit 2; }
code="$1/Quake-III-Arena/code"; shift
[ -f "$code/renderer/tr_curve.c" ] || { echo "run.sh: $code holds no patch code; next: pass the Quake III Arena checkout" >&2; exit 2; }
brush="${BRUSH:-$root/build/${PRESET:-debug}/brush}"
[ -x "$brush" ] || { echo "run.sh: $brush is not built; next: cmake --build build/${PRESET:-debug} --target brush" >&2; exit 2; }
work="${WORK:-$(mktemp -d)}"; mkdir -p "$work"
# The game's passes over its finished grids, cut out of its map loader for original.c to take in.
awk '/^int R_MergedWidthPoints\(/ {on = 1} /^void R_MovePatchSurfacesToHunk\(/ {on = 0} on' \
  "$code/renderer/tr_bsp.c" > "$work/seams.inc"
[ -s "$work/seams.inc" ] || { echo "run.sh: $code/renderer/tr_bsp.c holds no stitching passes; next: pass the Quake III Arena checkout" >&2; exit 2; }
"${CC:-gcc}" -std=gnu89 -O1 -w -ffp-contract=off -fno-strict-aliasing -fcommon -fgnu89-inline \
  -I"$code/renderer" -I"$work" "$here/original.c" "$code/game/q_shared.c" "$code/game/q_math.c" -lm \
  -o "$work/original"
maps=0; patches=0; vertices=0; differ=0
for map in "$@"; do
  name="$(basename "$map" .bsp)"
  "$work/original" "$map" > "$work/theirs"
  "$brush" grid "$map" --out="$work/ours" > /dev/null
  p="$(grep -c '^patch ' "$work/theirs" || true)"; v="$(grep -c '^v ' "$work/theirs" || true)"
  d=0
  if ! cmp -s "$work/theirs" "$work/ours"; then
    d="$(diff <(grep -n '' "$work/theirs") <(grep -n '' "$work/ours") | grep -c '^<' || true)"
    [ "$d" != 0 ] || d=1
    cp "$work/theirs" "$work/theirs.$name"; cp "$work/ours" "$work/ours.$name"
  fi
  echo "$name: patches=$p vertices=$v differing_lines=$d"
  maps=$((maps + 1)); patches=$((patches + p)); vertices=$((vertices + v)); differ=$((differ + d))
done
echo "total: maps=$maps patches=$patches vertices=$vertices differing_lines=$differ"
[ "$differ" = 0 ] || { echo "run.sh: grids differ; next: diff $work/theirs.<map> $work/ours.<map> names the lines" >&2; exit 1; }
