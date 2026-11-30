#!/usr/bin/env bash
# RUN THE ORIGINAL GAME for the classic-compare skill: its own agent tool (tools/agentshot.py in
# the original's checkout) stages the map at the skill on a fixed step, the player a god no monster
# notices, stood at --pos if given; dumps the entities at each of --times (game seconds after the
# level's first frame) and takes the picture at the last, with no status bar. The outputs are put
# in the shape the `se-original` lab reads: <out>/ents.<n>.json, state.json, shot.png, run.log.
#
# usage: original.sh --game=q1|q2 --map=<map> --out=<dir> [--skill=1] [--times=0.1,3]
#                    [--filter=monster_] [--pos="x y z"] [--angles="pitch yaw roll"]
#                    [--renderer=soft|gl] [--mod=xatrix|rogue] [--cmd="<console line>"]...
#   --renderer  Quake II only: gl (the default: coloured light, run under xvfb-run when there is no
#               display) or soft (its software renderer, which draws the light grey)
#   --mod       Quake II only: a mission pack's folder (xatrix or rogue) laid over baseq2, passed to
#               the original's tool as its --game
#
# ge:summary The classic-compare skill: the original game run by its own tools, outputs normalised
# ge:keywords classic-compare original vanilla agentshot agent_ents entity-dump fixed-step
# ge:skill classic-compare
set -euo pipefail

root="$(git rev-parse --show-toplevel)"
into="${GE_ORIGINALS:-$(dirname "$root")}"
game="" map="" out="" renderer="" mod="" skill=1 times="0.1,3" filter="monster_" pos="" angles=""
cmds=()
for a in "$@"; do
  case "$a" in
    --game=*) game="${a#*=}" ;;
    --map=*) map="${a#*=}" ;;
    --out=*) out="${a#*=}" ;;
    --skill=*) skill="${a#*=}" ;;
    --times=*) times="${a#*=}" ;;
    --filter=*) filter="${a#*=}" ;;
    --pos=*) pos="${a#*=}" ;;
    --angles=*) angles="${a#*=}" ;;
    --renderer=*) renderer="${a#*=}" ;;
    --mod=*) mod="${a#*=}" ;;
    --cmd=*) cmds+=(--cmd "${a#*=}") ;;
    *) echo "original.sh: unknown argument $a; next: see the usage at the top of this script" >&2; exit 2 ;;
  esac
done
[[ -n "$game" && -n "$map" && -n "$out" ]] ||
  { echo "original.sh: --game, --map and --out are needed; next: see the usage" >&2; exit 2; }
# Where each original keeps its clock: the game time of a level's first frame (measured with
# agent_ents at the first frame), added to --times so both games are sampled alike.
case "$game" in
  q1) dir="$into/quake"; first=1.2; nogun="r_drawviewmodel 0" ;;
  q2) dir="$into/quake2"; first=0.2; nogun="cl_gun 0" ;;
  *) echo "original.sh: --game=$game is not q1 or q2" >&2; exit 2 ;;
esac
[[ -z "$mod" || "$game" == q2 ]] ||
  { echo "original.sh: --mod is a Quake II mission pack; next: drop --mod for --game=$game" >&2; exit 2; }
[[ -x "$dir/tools/agentshot.py" ]] ||
  { echo "original.sh: no $dir/tools/agentshot.py; next: run scripts/setup.sh" >&2; exit 2; }

abs=() names=()
IFS=',' read -r -a rel <<<"$times"
for t in "${rel[@]}"; do
  v="$(awk -v a="$first" -v b="$t" 'BEGIN { printf "%g", a + b }')"
  abs+=("$v")
done
list="$(IFS=','; echo "${abs[*]}")"
last="${abs[${#abs[@]}-1]}"

mkdir -p "$out"
rm -f "$out"/raw.* "$out"/ents.*.json
# No status bar and no weapon in hand: our side draws the world alone.
args=(--map "$map" --skill "$skill" --fixed --ents "$list" --shot-at "$last" --nohud
      --cmd "$nogun" --out "$out/raw")
[[ -n "$filter" ]] && args+=(--ents-filter "$filter")
[[ -n "$mod" ]] && args+=(--game "$mod")
# shellcheck disable=SC2206  # the pose is three numbers, split on purpose
[[ -n "$pos" ]] && args+=(--pos $pos)
# shellcheck disable=SC2206
[[ -n "$angles" ]] && args+=(--angles $angles)
run=(python3 tools/agentshot.py)
if [[ "$game" == q2 && "${renderer:-gl}" == gl ]]; then
  args+=(--renderer gl)
  [[ -z "${DISPLAY:-}" ]] && run=(xvfb-run -a "${run[@]}")  # GL needs a display: a virtual one
else
  [[ "$game" == q2 ]] && args+=(--renderer soft)
  export SDL_VIDEODRIVER="${SDL_VIDEODRIVER:-dummy}"
fi
(cd "$dir" && "${run[@]}" "${args[@]}" "${cmds[@]}") >"$out/run.log" 2>&1 ||
  { tail -n 20 "$out/run.log" >&2; echo "original.sh: the original's run failed; next: read $out/run.log" >&2; exit 1; }

for i in "${!abs[@]}"; do
  src="$out/raw.ents.${abs[$i]}.json"
  [[ -f "$src" ]] || { echo "original.sh: no dump $src; next: read $out/run.log" >&2; exit 1; }
  mv "$src" "$out/ents.$i.json"
done
mv "$out/raw.json" "$out/state.json"
mv "$out/raw.png" "$out/shot.png"
[[ -f "$out/raw.log" ]] && mv "$out/raw.log" "$out/engine.log"
echo "original.sh: $out (ents.0..$(( ${#abs[@]} - 1 )).json, state.json, shot.png)"
