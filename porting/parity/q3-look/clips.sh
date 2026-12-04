#!/usr/bin/env bash
# Copyright (C) 2026 the gameengine2 authors (GPL-2.0-or-later)
#
# A FIGURE'S CLIPS AGAINST THE ORIGINAL'S (a working-area tool, porting/README.md): for each
# line of clips.txt, Quake III Arena itself takes a frame of a figure doing what the line says
# (shots.sh's `clip` mode), and two labs answer it:
# - q3-look draws the same figure playing the clips the line names, finds how far into each the
#   game's figure was, and scores the frame;
# - se-q3-world has the game's own rules play the line's commands, the window's own drawer draw
#   every frame of it, the parts timed to where q3-look found them, and scores its last frame
#   against the game's frame with the figure's shadow.
#
#   porting/parity/q3-look/clips.sh <quake3 checkout> <packs folder> <out folder> [labs] [clips.txt] [names...]
#
# <packs folder> holds `baseq3`; [labs] is the labs executable (build/debug/labs). The out
# folder gets <name>/ (the game's frames and their .json), <name>.lab/ and <name>.win/ (each
# lab's sheet and metrics) and scores.tsv, a line a clip: name; q3-look's share of pixels within
# 4 levels and each part's time into its clip; the window's share, how long the rules had the
# figure at it, how far its legs and torso ended from q3-look's times (ms); and `same` when the
# rules played the clips the line names (else the two labs' clip numbers).
# With names after the list only those clips are taken and their lines added to scores.tsv;
# CLIPS_KEEP=1 keeps the game's frames a folder already holds and runs the labs alone.
set -euo pipefail
[ $# -ge 3 ] || { echo "clips.sh: usage: clips.sh <quake3 checkout> <packs folder> <out folder> [labs] [clips.txt] [names...]; next: pass the three" >&2; exit 2; }
here="$(cd "$(dirname "$0")" && pwd)"
q3="$1"; packs="$2"; out="$3"; labs="${4:-build/debug/labs}"; list="${5:-$here/clips.txt}"
shift $(( $# < 5 ? $# : 5 ))
[ -x "$labs" ] || { echo "clips.sh: $labs is not built; next: cmake --build build/debug --target labs" >&2; exit 2; }
mkdir -p "$out"
out="$(cd "$out" && pwd)"
[ $# -gt 0 ] || : > "$out/scores.tsv"
while IFS= read -r line; do
  case "$line" in "#"* | "") continue ;; esac
  shot="${line%%##*}"; flags="${line#*##}"
  read -r name map _ _ _ _ _ figure angle range _ <<< "$shot"
  if [ $# -gt 0 ]; then case " $* " in *" $name "*) ;; *) continue ;; esac; fi
  held=--held=models/weapons2/machinegun/machinegun.md3
  case "$flags" in *--held=*) held= ;; esac
  rm -rf "$out/$name.lab"
  if [ -z "${CLIPS_KEEP:-}" ] || [ ! -s "$out/$name/shadow/$name.png" ]; then
    rm -rf "$out/$name"
    mkdir -p "$out/$name"
    echo "$shot" > "$out/$name/view.txt"
    "$here/shots.sh" "$q3" "$out/$name/view.txt" "$out/$name" clip > /dev/null
    rm -f "$out/$name/view.txt"
  fi
  # shellcheck disable=SC2086
  ASAN_OPTIONS=detect_leaks=0 "$labs" q3-look --basedir="$packs" --map="$map" --orig="$out/$name" \
    --figure="$figure" $held --third-range="$range" --third-angle="$angle" $flags \
    --out="$out/$name.lab" > "$out/$name.log" 2>&1 || echo "clips.sh: $name: the lab failed; next: read $out/$name.log" >&2
  got() { awk -v k="$name.$2" '$1 == k { print $2 }' "$1"; }
  legs="$(got "$out/$name.log" legs-played)"; torso="$(got "$out/$name.log" torso-played)"
  commands="$(cut -d' ' -f12- <<< "$(tr -s ' ' <<< "$shot")")"
  read -r _ _ x y z pitch yaw _ _ _ frames _ <<< "$shot"
  rm -rf "$out/$name.win"
  ASAN_OPTIONS=detect_leaks=0 "$labs" se-q3-world --basedir="$packs" --map="$map" \
    --orig="$out/$name/shadow" --look=classic --figure="$figure" --act="$commands" \
    --from="$x $y $z $pitch $yaw" --act-ms=$(( (frames + 3) * 11 )) --legs-ms="${legs:-0}" \
    --torso-ms="${torso:-0}" --third-range="$range" --third-angle="$angle" \
    --out="$out/$name.win" > "$out/$name.win.log" 2>&1 || echo "clips.sh: $name: the window's lab failed; next: read $out/$name.win.log" >&2
  same=same
  for part in legs torso; do
    a="$(got "$out/$name.log" $part-clip)"; b="$(got "$out/$name.win.log" $part-clip)"
    [ "$a" = "$b" ] || same="$part $a/$b"
  done
  printf '%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\n' "$name" "$(got "$out/$name.log" within-4)" "$legs" "$torso" \
    "$(got "$out/$name.win.log" within-4)" "$(got "$out/$name.win.log" act-ms)" \
    "$(got "$out/$name.win.log" legs-ahead)" "$(got "$out/$name.win.log" torso-ahead)" "$same" | tee -a "$out/scores.tsv"
done < "$list"
