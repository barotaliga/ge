#!/usr/bin/env bash
# Copyright (C) 2026 the gameengine2 authors (GPL-2.0-or-later)
#
# THE PICTURE PARITY CHECK (a working-area tool, porting/README.md): every JPEG picture given,
# decoded by the decoder Quake III Arena bundles as the game's loader drives it (original.c) and by
# genres/brush's reader (`brush picture`), and the two lists of sizes and RGBA hashes held to each
# other by text.
#
#   porting/parity/q3-pictures/run.sh <quake3 checkout> <folder of .jpg files>...
#
# The checkout is the reference beside this one (porting/README.md names it); the pictures are the
# player's own, unpacked from their packs to a scratch folder (every `.jpg` under each folder is
# read). Needs `brush` built (cmake --build build/debug --target brush; PRESET picks another).
# Prints the counts and exits 1 when any picture differs; the two lists stay in the work folder
# (WORK, a temporary folder by default). A grey picture is left out of the comparison: the game's
# loader runs past its buffer on one, ours reads it as grey.
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
root="$(cd "$here/../../.." && pwd)"
[ $# -ge 2 ] || { echo "run.sh: usage: run.sh <quake3 checkout> <folder of .jpg files>...; next: pass both" >&2; exit 2; }
jpeg="$1/Quake-III-Arena/code/jpeg-6"; shift
[ -f "$jpeg/jidctflt.c" ] || { echo "run.sh: $jpeg holds no JPEG decoder; next: pass the Quake III Arena checkout" >&2; exit 2; }
brush="$root/build/${PRESET:-debug}/brush"
[ -x "$brush" ] || { echo "run.sh: $brush is not built; next: cmake --build build/${PRESET:-debug} --target brush" >&2; exit 2; }
work="${WORK:-$(mktemp -d)}"; mkdir -p "$work"
# The decoder as the game builds it: its own configuration (the float transform, four bytes a
# pixel), every operation in float as written, no contraction. Its memory and error files, which
# call into the renderer, are stood in for by original.c.
parts="jdapimin jdapistd jdatasrc jdcoefct jdcolor jddctmgr jdhuff jdinput jdmainct jdmarker jdmaster jdpostct jdsample jdtrans jcomapi jutils jidctflt jmemmgr"
files=(); for p in $parts; do files+=("$jpeg/$p.c"); done
"${CC:-gcc}" -std=gnu89 -O2 -w -ffp-contract=off -fno-strict-aliasing -fcommon -fgnu89-inline \
  -I"$jpeg" "$here/original.c" "${files[@]}" -lm -o "$work/original"
find "$@" -type f -iname '*.jpg' | LC_ALL=C sort > "$work/list"
[ -s "$work/list" ] || { echo "run.sh: no .jpg under $*; next: unpack the packs' pictures there" >&2; exit 2; }
xargs -a "$work/list" -d '\n' "$work/original" > "$work/theirs"
: > "$work/ours"
# The tool takes its files as words: a few hundred a run.
split -l 200 "$work/list" "$work/part."
for part in "$work"/part.*; do
  xargs -a "$part" -d '\n' "$brush" picture --out="$work/ours.part" > /dev/null
  cat "$work/ours.part" >> "$work/ours"
done
rm -f "$work"/part.* "$work/ours.part"
skipped="$(grep -c ' skipped$' "$work/theirs" || true)"
grep ' skipped$' "$work/theirs" | sed 's/ skipped$//' > "$work/skip" || true
grep -v ' skipped$' "$work/theirs" > "$work/theirs.kept" || true
grep -v -F -f "$work/skip" "$work/ours" > "$work/ours.kept" || cp "$work/ours" "$work/ours.kept"
[ -s "$work/skip" ] || cp "$work/ours" "$work/ours.kept"
d="$(diff "$work/theirs.kept" "$work/ours.kept" | grep -c '^<' || true)"
echo "pictures=$(wc -l < "$work/list") differ=$d grey_left_out=$skipped"
[ "$d" = 0 ] || { echo "run.sh: pictures differ; next: diff $work/theirs.kept $work/ours.kept names them, then decode one with both and compare the bytes" >&2; exit 1; }
