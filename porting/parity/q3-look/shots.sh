#!/usr/bin/env bash
# Copyright (C) 2026 the gameengine2 authors (GPL-2.0-or-later)
#
# THE ORIGINAL'S PICTURES FOR THE LOOK CHECK (a working-area tool, porting/README.md): Quake III
# Arena itself, built from the checkout beside this one, stood at each view of a list and its
# frame kept, so ours can be drawn from the same eye and held to it pixel by pixel.
#
#   porting/parity/q3-look/shots.sh <quake3 checkout> <views> <out folder> [world|all|light|light-all|figure|figure-light]
#
# <views> is scenes.mjs's output: `<name> <map> <x> <y> <z> <pitch> <yaw>` a line. For each the
# out folder gets <name>.png (640 x 480, the frame as the full-screen game shows it: overbright
# on, the gamma table applied), <name>.json (the eye, the angles, the field of view and the game
# time of that frame, under "state") and <name>.log. `world` (the default) leaves every entity
# out (`r_drawentities 0`: items, players, doors), so the picture is the map alone; `all` keeps
# them. Either way: no HUD, no held weapon, no shadow blob, the world frozen before the shot.
# `light` is `world` with the player holding Quad Damage: the map alone under the blue light the
# power-up casts from where the player stands (its radius 200 to 231 units, picked anew each
# frame), for the lab's `--player-light="200 0.2 0.2 1" --light-flicker=32`; `light-all` is `all`
# with it (doors and mirrors' views under the light).
#
# `figure` takes each frame in third person (`cg_thirdPerson 1`), the player's own figure in
# view with the machinegun it spawns with, held on its first frame (`cg_animSpeed 0`), for the
# lab's `--figure`. A view's line may then go on: `<figure> <angle> <range>` (`visor/red 160
# 100`; the defaults are sarge, 0 and 40, the game's own). The place is the player's then, not
# the eye's; the .json's `state.eye` is the camera the game put behind the figure.
# The figure hops once where it is put down, long before the shot: a figure that has done
# anything but stand has its torso follow its view's pitch (three quarters of it), one that has
# only stood keeps it level while the pitch is within 20 degrees, and a view put down a hair
# above its floor would land and a view put down on it would not. The lab's stand lands too.
# `figure-light` is `figure` holding Quad Damage: the figure under its own light and in the
# power-up's shell (the lab's `--shell=powerups/quad --held-shell=powerups/quadWeapon`).
#
# The checkout needs its game built (`make`) and the player's packs in its baseq3 (links will
# do). It needs a GL display: this runs each shot under xvfb-run (Mesa's software GL). The bot
# library stops the game on Linux when a map loads, so bots are switched off through an
# autoexec.cfg in the tool's own scratch home (`baseq3/agent/home/baseq3`, never the player's).
set -euo pipefail
[ $# -ge 3 ] || { echo "shots.sh: usage: shots.sh <quake3 checkout> <views> <out folder> [world|all|light|light-all|figure|figure-light]; next: pass the three" >&2; exit 2; }
q3="$(cd "$1" && pwd)"; views="$2"; out="$3"; what="${4:-world}"
[ -x "$q3/quake3" ] || { echo "shots.sh: $q3/quake3 is not built; next: make -C $q3" >&2; exit 2; }
[ -e "$q3/baseq3/pak0.pk3" ] || { echo "shots.sh: $q3/baseq3 holds no pak0.pk3; next: link the player's packs there" >&2; exit 2; }
[ -s "$views" ] || { echo "shots.sh: $views lists no view; next: node $(dirname "$0")/scenes.mjs <packs folder> > $views" >&2; exit 2; }
command -v xvfb-run > /dev/null || { echo "shots.sh: no xvfb-run; next: install xvfb" >&2; exit 2; }
mkdir -p "$out" "$q3/baseq3/agent/home/baseq3"
out="$(cd "$out" && pwd)"
echo "set bot_enable 0" > "$q3/baseq3/agent/home/baseq3/autoexec.cfg"
case "$what" in
  world) extra=(--cmd "cg_drawGun 0" --cmd "r_drawentities 0") ;;
  all) extra=(--cmd "cg_drawGun 0") ;;
  light) extra=(--cmd "cg_drawGun 0" --cmd "r_drawentities 0" --cmd "give Quad Damage") ;;
  light-all) extra=(--cmd "cg_drawGun 0" --cmd "give Quad Damage") ;;
  figure) extra=(--cmd "cg_thirdPerson 1" --cmd "cg_animSpeed 0" --cmd "cg_deferPlayers 0"
                 --cmd "+moveup" --cmd "agent_sleep 8 -moveup") ;;
  figure-light) extra=(--cmd "cg_thirdPerson 1" --cmd "cg_animSpeed 0" --cmd "cg_deferPlayers 0"
                       --cmd "+moveup" --cmd "agent_sleep 8 -moveup" --cmd "give Quad Damage") ;;
  *) echo "shots.sh: no mode '$what'; next: world, all, light, light-all, figure or figure-light" >&2; exit 2 ;;
esac
failed=0
while read -r name map x y z pitch yaw figure angle range; do
  [ -n "$name" ] || continue
  own=()
  if [ "$what" = figure ] || [ "$what" = figure-light ]; then
    own=(--cmd "model ${figure:-sarge}" --cmd "cg_thirdPersonAngle ${angle:-0}"
         --cmd "cg_thirdPersonRange ${range:-40}")
  fi
  if ! xvfb-run -a -s "-screen 0 1024x768x24" "$q3/tools/agentshot.py" --map "$map" \
      --pos "$x" "$y" "$z" --angles "$pitch" "$yaw" 0 --nohud --pause \
      --cmd "cg_shadows 0" "${extra[@]}" "${own[@]}" --out "$out/$name" > /dev/null 2>&1; then
    echo "shots.sh: $name: the original took no picture; next: read $out/$name.log" >&2
    failed=$((failed + 1))
  fi
done < "$views"
echo "shots: $(ls "$out"/*.png 2> /dev/null | wc -l) pictures in $out, $failed failed"
[ "$failed" = 0 ]
