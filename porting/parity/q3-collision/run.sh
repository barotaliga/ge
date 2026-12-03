#!/usr/bin/env bash
# Copyright (C) 2026 the gameengine2 authors (GPL-2.0-or-later)
#
# THE 46 COLLISION PARITY CHECK (a working-area tool, porting/README.md): every query original.c
# makes on a map, answered by Quake III Arena's own collision code and by genres/brush's tracer
# (`brush trace`), and the two answer files held to each other by text: every float by its bits.
# Also every curved patch's solid (planes, facets, borders).
# One place is asked about by hand: `original <map.bsp> <cases> --near <x> <y> <z> <reach>` (built
# as below) writes the cases, `brush trace <map.bsp> --cases=<file> --out=<file>` answers them.
#
#   porting/parity/q3-collision/run.sh <quake3 checkout> <cases per map> <map.bsp>...
#
# The checkout is the reference beside this one (porting/README.md names it); the maps are the
# player's own, unpacked from their packs to a scratch folder. Needs `brush` built
# (cmake --build build/debug --target brush; PRESET picks another). Prints one line a map and
# exits 1 when any answer differs; the differing files stay in the work folder (WORK, a temporary
# folder by default).
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
root="$(cd "$here/../../.." && pwd)"
[ $# -ge 3 ] || { echo "run.sh: usage: run.sh <quake3 checkout> <cases per map> <map.bsp>...; next: pass the three" >&2; exit 2; }
code="$1/Quake-III-Arena/code"; cases="$2"; shift 2
[ -f "$code/qcommon/cm_trace.c" ] || { echo "run.sh: $code holds no collision source; next: pass the Quake III Arena checkout" >&2; exit 2; }
brush="$root/build/${PRESET:-debug}/brush"
[ -x "$brush" ] || { echo "run.sh: $brush is not built; next: cmake --build build/${PRESET:-debug} --target brush" >&2; exit 2; }
work="${WORK:-$(mktemp -d)}"; mkdir -p "$work"
# The original's float rules: every operation in float or double as written, no contraction.
"${CC:-gcc}" -std=gnu89 -O2 -w -ffp-contract=off -fno-strict-aliasing -fcommon -fgnu89-inline \
  -I"$code/qcommon" -I"$code/game" "$here/original.c" "$code/qcommon/cm_load.c" \
  "$code/qcommon/cm_trace.c" "$code/qcommon/cm_patch.c" "$code/qcommon/cm_polylib.c" \
  "$code/qcommon/cm_test.c" "$code/game/q_math.c" "$code/game/q_shared.c" -lm -o "$work/original"
bad=0
for map in "$@"; do
  name="$(basename "$map" .bsp)"
  "$work/original" "$map" "$cases" > "$work/$name.theirs" 2> "$work/$name.note"
  "$brush" trace "$map" --cases="$work/$name.theirs" --out="$work/$name.ours" > "$work/$name.json"
  "$work/original" "$map" 0 --patches > "$work/$name.patches.theirs"
  "$brush" trace "$map" --patches --out="$work/$name.patches.ours" > /dev/null
  d="$(diff "$work/$name.theirs" "$work/$name.ours" | grep -c '^<' || true)"
  p="$(diff "$work/$name.patches.theirs" "$work/$name.patches.ours" | grep -c '^<' || true)"
  echo "$name queries=$(wc -l < "$work/$name.theirs") differ=$d patch_lines=$(wc -l < "$work/$name.patches.theirs") patch_differ=$p $(sed 's/^original: //' "$work/$name.note")"
  if [ "$d" != 0 ] || [ "$p" != 0 ]; then bad=1; else rm -f "$work/$name.theirs" "$work/$name.ours" "$work/$name.patches.theirs" "$work/$name.patches.ours"; fi
done
[ "$bad" = 0 ] || { echo "run.sh: answers differ; next: diff the .theirs and .ours files in $work, the first differing line is the query to step through" >&2; exit 1; }
