#!/usr/bin/env bash
# Copyright (C) 2026 the gameengine2 authors (GPL-3.0-or-later)
#
# THE ORIGINAL'S PICTURES FOR RETURN TO CASTLE WOLFENSTEIN'S LOOK CHECK (a working-area tool,
# porting/README.md): the game itself, built in the checkout beside this one, stood at each view
# of a list and its frame kept, so ours can be drawn from the same eye and held to it pixel by
# pixel (the se-rtcw-world lab's --orig).
#
#   porting/parity/rtcw-look/shots.sh <rtcw checkout> <views> <out folder> [world|all]
#
# <views> holds `<name> <map> <x> <y> <z> <pitch> <yaw>` a line: the player's origin (the eye is
# 40 over it standing) and the view's angles (pitch positive looks down). A map named mp_* is
# taken in the multiplayer game (as an Allied lieutenant), any other in the campaign's. For each
# the out folder gets <name>.png (640 x 480, as the full-screen game shows it: overbright on, the
# gamma table applied), <name>.json (the eye, the angles, the field of view and the game time of
# that frame, under "state") and <name>.log. `world` (the default) leaves every entity out
# (`r_drawentities 0`), so the picture is the map alone; `all` keeps them. Either way: no HUD, no
# held weapon, the world frozen before the shot, and a campaign map's opening film cut short
# (`cameraInterrupt`), as a player's key does.
#
# Many spots of a map at once: tour.py beside this, one start a map.
#
# The checkout needs both programs built (`make`) and the player's packs in its main/ (links will
# do). The tool starts xvfb-run itself where there is no display (Mesa's software GL).
set -euo pipefail
[ $# -ge 3 ] || { echo "shots.sh: usage: shots.sh <rtcw checkout> <views> <out folder> [world|all]; next: pass the three" >&2; exit 2; }
rtcw="$(cd "$1" && pwd)"; views="$2"; out="$3"; what="${4:-world}"
[ -x "$rtcw/wolfsp" ] && [ -x "$rtcw/wolfmp" ] || { echo "shots.sh: $rtcw is not built; next: make -C $rtcw" >&2; exit 2; }
[ -e "$rtcw/main/pak0.pk3" ] || { echo "shots.sh: $rtcw/main holds no pak0.pk3; next: link the player's packs there" >&2; exit 2; }
[ -s "$views" ] || { echo "shots.sh: $views lists no view; next: write one line a view: <name> <map> <x> <y> <z> <pitch> <yaw>" >&2; exit 2; }
mkdir -p "$out"
out="$(cd "$out" && pwd)"
case "$what" in
  world) extra=(--cmd "cg_drawGun 0" --cmd "r_drawentities 0") ;;
  all) extra=(--cmd "cg_drawGun 0") ;;
  *) echo "shots.sh: no mode '$what'; next: world or all" >&2; exit 2 ;;
esac
failed=0
while read -r name map x y z pitch yaw; do
  [ -n "$name" ] || continue
  case "$name" in \#*) continue ;; esac
  game=(--cmd "cameraInterrupt")
  case "$map" in mp_*) game=(--mp --team allies --class lieutenant) ;; esac
  if ! timeout 300 "$rtcw/tools/agentshot.py" --map "$map" --pos "$x" "$y" "$z" \
      --angles "$pitch" "$yaw" 0 --nohud --pause "${game[@]}" "${extra[@]}" \
      --out "$out/$name" > /dev/null 2>&1; then
    echo "shots.sh: $name: the original took no picture; next: read $out/$name.log" >&2
    failed=$((failed + 1))
  fi
done < "$views"
echo "shots: $(ls "$out"/*.png 2> /dev/null | wc -l) pictures in $out, $failed failed"
[ "$failed" = 0 ]
