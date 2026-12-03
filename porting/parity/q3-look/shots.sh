#!/usr/bin/env bash
# Copyright (C) 2026 the gameengine2 authors (GPL-2.0-or-later)
#
# THE ORIGINAL'S PICTURES FOR THE LOOK CHECK (a working-area tool, porting/README.md): Quake III
# Arena itself, built from the checkout beside this one, stood at each view of a list and its
# frame kept, so ours can be drawn from the same eye and held to it pixel by pixel.
#
#   porting/parity/q3-look/shots.sh <quake3 checkout> <views> <out folder> [world|all]
#
# <views> is scenes.mjs's output: `<name> <map> <x> <y> <z> <pitch> <yaw>` a line. For each the
# out folder gets <name>.png (640 x 480, the frame as the full-screen game shows it: overbright
# on, the gamma table applied), <name>.json (the eye, the angles, the field of view and the game
# time of that frame, under "state") and <name>.log. `world` (the default) leaves every entity
# out (`r_drawentities 0`: items, players, doors), so the picture is the map alone; `all` keeps
# them. Either way: no HUD, no held weapon, no shadow blob, the world frozen before the shot.
#
# The checkout needs its game built (`make`) and the player's packs in its baseq3 (links will
# do). It needs a GL display: this runs each shot under xvfb-run (Mesa's software GL). The bot
# library stops the game on Linux when a map loads, so bots are switched off through an
# autoexec.cfg in the tool's own scratch home (`baseq3/agent/home/baseq3`, never the player's).
set -euo pipefail
[ $# -ge 3 ] || { echo "shots.sh: usage: shots.sh <quake3 checkout> <views> <out folder> [world|all]; next: pass the three" >&2; exit 2; }
q3="$(cd "$1" && pwd)"; views="$2"; out="$3"; what="${4:-world}"
[ -x "$q3/quake3" ] || { echo "shots.sh: $q3/quake3 is not built; next: make -C $q3" >&2; exit 2; }
[ -e "$q3/baseq3/pak0.pk3" ] || { echo "shots.sh: $q3/baseq3 holds no pak0.pk3; next: link the player's packs there" >&2; exit 2; }
[ -s "$views" ] || { echo "shots.sh: $views lists no view; next: node $(dirname "$0")/scenes.mjs <packs folder> > $views" >&2; exit 2; }
command -v xvfb-run > /dev/null || { echo "shots.sh: no xvfb-run; next: install xvfb" >&2; exit 2; }
mkdir -p "$out" "$q3/baseq3/agent/home/baseq3"
out="$(cd "$out" && pwd)"
echo "set bot_enable 0" > "$q3/baseq3/agent/home/baseq3/autoexec.cfg"
extra=(); [ "$what" = all ] || extra=(--cmd "r_drawentities 0")
failed=0
while read -r name map x y z pitch yaw; do
  [ -n "$name" ] || continue
  if ! xvfb-run -a -s "-screen 0 1024x768x24" "$q3/tools/agentshot.py" --map "$map" \
      --pos "$x" "$y" "$z" --angles "$pitch" "$yaw" 0 --nohud --pause \
      --cmd "cg_drawGun 0" --cmd "cg_shadows 0" "${extra[@]}" --out "$out/$name" > /dev/null 2>&1; then
    echo "shots.sh: $name: the original took no picture; next: read $out/$name.log" >&2
    failed=$((failed + 1))
  fi
done < "$views"
echo "shots: $(ls "$out"/*.png 2> /dev/null | wc -l) pictures in $out, $failed failed"
[ "$failed" = 0 ]
