#!/usr/bin/env bash
# Copyright (C) 2026 the gameengine2 authors (GPL-2.0-or-later)
#
# THE MATERIAL PARITY CHECK (a working-area tool, porting/README.md): a set of shader scripts read
# by Quake III Arena's own script reader (original.c) and by genres/brush's (`brush material`),
# every material printed as text by both and the two texts held to each other; then the same for
# damaged copies of the scripts, which is where the reader's handling of bad words shows.
#
#   porting/parity/q3-materials/run.sh <quake3 checkout> <scripts list> [<pictures list>] [<rounds>]
#
# The checkout is the reference beside this one (porting/README.md names it). <scripts list> is a
# file naming the player's own script files on disk (unpacked from their packs to a scratch
# folder), one a line, in the game's listing order: the pack searched first first, each pack's
# files in the pack's own order. <pictures list> names the pictures those packs hold, one a line
# (none: every picture is there). <rounds> (default 200) is how many damaged sets are compared:
# in each, one script has a few words dropped, doubled, swapped or its lines joined or split
# (mutate.mjs, by a seeded stream, so a round can be run again). Every set is compared four ways:
# stages joined or not, adds joined or not.
#
# Needs `brush` built (cmake --build build/debug --target brush; PRESET picks another). Prints the
# counts and exits 1 when any material differs; the differing texts stay in the work folder (WORK,
# a temporary folder by default). Ours prints more than the original keeps (where a definition
# stands, why it was refused, the sun's numbers): those are cut before the comparison.
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
root="$(cd "$here/../../.." && pwd)"
[ $# -ge 2 ] || { echo "run.sh: usage: run.sh <quake3 checkout> <scripts list> [<pictures list>] [<rounds>]; next: pass the first two" >&2; exit 2; }
code="$1/Quake-III-Arena/code"; list="$2"; pictures="${3:-}"; rounds="${4:-200}"
[ -f "$code/renderer/tr_shader.c" ] || { echo "run.sh: $code holds no script reader; next: pass the Quake III Arena checkout" >&2; exit 2; }
[ -s "$list" ] || { echo "run.sh: $list names no script; next: write the scripts' paths there, in the game's listing order" >&2; exit 2; }
brush="${BRUSH:-$root/build/${PRESET:-debug}/brush}"
[ -x "$brush" ] || { echo "run.sh: $brush is not built; next: cmake --build build/${PRESET:-debug} --target brush" >&2; exit 2; }
work="${WORK:-$(mktemp -d)}"; mkdir -p "$work"
"${CC:-gcc}" -std=gnu89 -O1 -w -ffp-contract=off -fno-strict-aliasing -fcommon -fgnu89-inline \
  -I"$code/renderer" "$here/original.c" "$code/game/q_shared.c" "$code/game/q_math.c" -lm \
  -o "$work/original"
have=(); [ -z "$pictures" ] || have=("--pictures=$pictures")

# One set of scripts ($1: a file of their paths), compared four ways. Prints "<materials> <differ>".
compare() {
  local set="$1" total=0 differ=0 d
  mapfile -t scripts < "$set"
  for ways in "" "--no-join" "--no-add" "--no-join --no-add"; do
    # shellcheck disable=SC2086
    "$brush" material "${scripts[@]}" "${have[@]}" $ways --out="$work/ours.full" > /dev/null
    sed -E -e 's/^(material .*) \[[^]]*\]$/\1/' -e 's/^  refused: .*/  refused/' -e '/^  sun /d' \
      "$work/ours.full" > "$work/ours"
    grep '^material ' "$work/ours" | cut -c10- > "$work/names"
    # shellcheck disable=SC2086
    "$work/original" --names="$work/names" "${have[@]}" $ways "${scripts[@]}" > "$work/theirs" || {
      echo "run.sh: the original's reader stopped on $set ($ways); next: run $work/original by hand" >&2; exit 1; }
    d="$(diff "$work/theirs" "$work/ours" | grep -c '^[<>] *material ' || true)"
    if ! cmp -s "$work/theirs" "$work/ours"; then
      [ "$d" != 0 ] || d=1
      cp "$work/theirs" "$work/theirs.differ"; cp "$work/ours" "$work/ours.differ"; cp "$set" "$work/set.differ"
      echo "$ways" > "$work/ways.differ"
    fi
    total=$((total + $(wc -l < "$work/names"))); differ=$((differ + d))
  done
  echo "$total $differ"
}

read -r materials differ < <(compare "$list")
echo "stock: scripts=$(wc -l < "$list") materials_x4=$materials differ=$differ"
bad=$differ
damaged=0; damaged_differ=0
for round in $(seq 1 "$rounds"); do
  node "$here/mutate.mjs" "$list" "$work/damaged" "$round" > "$work/damaged.list"
  read -r m d < <(compare "$work/damaged.list")
  damaged=$((damaged + m)); damaged_differ=$((damaged_differ + d))
  if [ "$d" != 0 ]; then
    echo "round $round differs ($d): $(cat "$work/damaged/what.txt")"
    cp "$work/theirs.differ" "$work/theirs.round$round"; cp "$work/ours.differ" "$work/ours.round$round"
    cp -r "$work/damaged" "$work/damaged.round$round"
  fi
done
echo "damaged: rounds=$rounds materials_x4=$damaged differ=$damaged_differ"
bad=$((bad + damaged_differ))
[ "$bad" = 0 ] || { echo "run.sh: materials differ; next: diff $work/theirs.differ $work/ours.differ (or a round's pair) names them" >&2; exit 1; }
