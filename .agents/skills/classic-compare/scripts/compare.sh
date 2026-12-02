#!/usr/bin/env bash
# COMPARE ONE SCENARIO between the original game and ours (the classic-compare skill's loop): the
# original run by scripts/original.sh, then the `se-original` lab staging the same in our game on
# the same packs, which writes the side-by-side picture, the entity table and the move chart to
# previews/se-original/ (its index.md is the contact sheet).
#
# usage: compare.sh <scenario.env> [--packs=<folder holding id1/ or baseq2/>] [--preset=debug]
#                   [--out=<dir>] [-- <more lab flags>]
#   <scenario.env>  a scenario (this skill's scenarios/): GAME MOD MAP SKILL TIMES FILTER POS ANGLES
#                   ENTER (Quake II: seconds after the map's start at which the original's player
#                   began to act; ours is kept out of the world till then)
#                   (MOD: a mission pack's folder beside the base game's, e.g. hipnotic)
#   --packs         the folder the original's packs came from, holding id1/ (q1) or baseq2/ (q2);
#                   default: the original's own checkout
#
# ge:summary The classic-compare skill's loop: a scenario run in the original game and in ours
# ge:keywords classic-compare original vanilla compare scenario se-original side-by-side
# ge:skill classic-compare
set -euo pipefail

scenario="${1:?usage: compare.sh <scenario.env> [--packs=..] [--preset=..] [-- lab flags]}"
shift
[[ -f "$scenario" ]] || { echo "compare.sh: no scenario at $scenario" >&2; exit 2; }
root="$(git rev-parse --show-toplevel)"
into="${GE_ORIGINALS:-$(dirname "$root")}"
preset=debug packs="" out="" extra=()
while (($#)); do
  case "$1" in
    --packs=*) packs="${1#*=}" ;;
    --preset=*) preset="${1#*=}" ;;
    --out=*) out="${1#*=}" ;;
    --) shift; extra=("$@"); break ;;
    *) echo "compare.sh: unknown argument $1; next: see the usage at the top of this script" >&2; exit 2 ;;
  esac
  shift
done
GAME="" MOD="" RENDERER="" MAP="" SKILL=1 TIMES="0.1,3" FILTER="monster_" POS="" ANGLES="" ENTER=0 CMDS=() CVARS=""
# shellcheck disable=SC1090
source "$scenario"
name="$(basename "$scenario" .env)"
out="${out:-$root/build/classic-compare/$name}"
case "$GAME" in
  q1) folder="id1"; packs="${packs:-$into/quake}" ;;
  q2) folder="baseq2"; packs="${packs:-$into/quake2}" ;;
  *) echo "compare.sh: the scenario's GAME=$GAME is not q1 or q2" >&2; exit 2 ;;
esac
orig=(--game="$GAME" --map="$MAP" --skill="$SKILL" --times="$TIMES" --filter="$FILTER"
      --out="$out/original")
[[ -n "$MOD" ]] && { orig+=(--mod="$MOD"); folder="$MOD"; }
[[ -n "$POS" ]] && orig+=(--pos="$POS")
[[ -n "$ANGLES" ]] && orig+=(--angles="$ANGLES")
[[ -n "$RENDERER" ]] && orig+=(--renderer="$RENDERER")
for c in "${CMDS[@]}"; do orig+=(--cmd="$c"); done
"$root/.agents/skills/classic-compare/scripts/original.sh" "${orig[@]}"

labs="$root/build/$preset/labs"
[[ -x "$labs" ]] || { echo "compare.sh: no $labs; next: make build PRESET=$preset" >&2; exit 2; }
"$labs" se-original --game="$packs/$folder" --map="$MAP" --skill="$SKILL" --times="$TIMES" \
  --filter="$FILTER" --original="$out/original" --cvars="$CVARS" --enter="$ENTER" "${extra[@]}"
echo "compare.sh: the original's run in $out/original; ours and the comparison in previews/se-original/"
