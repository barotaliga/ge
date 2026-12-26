#!/usr/bin/env bash
# A CLASSIC GAME'S STATUS BAR HELD TO THE ORIGINAL'S, in one command: the original is started once a
# MOMENT (a fresh start, hurt, a power running, the scores held up) by its own agent tool, its frame
# kept with the player's state, and the game's HUD lab draws ours from that state over the same frame
# and scores it.
#
# usage: original_hud.sh --game=q1|q2|q3 --install=<folder> [--moments=<a,b>] [--out=<folder>]
#                        [--preset=debug] [--keep] [-- <more lab flags>]
#   --install   the folder that holds the game's own folder of packs (id1, baseq2, baseq3); give
#               ours the same packs the original's checkout holds
#   --moments   only these (all by default: the table under EACH GAME'S MOMENTS)
#   --keep      the original's pictures already in <out> stand: draw and score ours alone
# The original's checkout is beside this one ($GE_ORIGINALS moves it), built, with the packs in its
# game folder (the classic-compare skill).
# Writes <out>/original/<moment>.png, .json and .cmds (the lines that staged it), and
# <moment>-bare.png: the same frame with nothing drawn over the view, which ours is laid on (Quake's
# bar covers its strip whole, so it has none).
# The report is <out>/previews/<lab>/index.md. Exit 1 when a moment or the lab failed.
#
# ge:summary A classic game's status bar held to the original's: its moments shot, ours scored
# ge:keywords original-hud hud status-bar original compare-original classic-compare moments
# ge:keywords agentshot agent_capture bare se-hud se-q2-hud se-q3-hud
# ge:skill classic-compare
set -euo pipefail

say() { echo "original_hud: $*" >&2; }
game="" install="" only="" out="" preset=debug keep=0 extra=()
while (($#)); do
  case "$1" in
    --game=*) game="${1#*=}" ;;
    --install=*) install="${1#*=}" ;;
    --moments=*) only="${1#*=}" ;;
    --out=*) out="${1#*=}" ;;
    --preset=*) preset="${1#*=}" ;;
    --keep) keep=1 ;;
    --) shift; extra=("$@"); break ;;
    *) say "unknown argument $1; next: see the usage at the top of this script"; exit 2 ;;
  esac
  shift
done
[[ -n "$game" && -n "$install" ]] ||
  { say "--game and --install are needed; next: see the usage at the top of this script"; exit 2; }
root="$(git -C "$(dirname "$0")" rev-parse --show-toplevel)"
into="${GE_ORIGINALS:-$(dirname "$root")}"

# EACH GAME'S MOMENTS: `name|map|the agent tool's flags`, a console line a --cmd. What a moment needs
# is given or picked up in the original, so its state is one the game itself can be in. `bare` is
# what takes everything drawn over the view away. The labs know the names: a moment whose picture
# needs more than the state file holds is staged there under its name.
moments=() bare=""
# Walks through the thing lying at the first place, then stands at the second.
taken() { echo "--cmd 'setpos $1 $2 $3' --cmd 'agent_sleep 8 setpos $4 $5 $6 0 90 0'"; }
case "$game" in
  q1)
    dir="$into/quake" folder=id1 lab=se-hud
    moments=(
      "start|e1m1|"
      "all|e1m1|--cmd 'impulse 9'"
      "low|e1m1|--cmd 'give h 18' --cmd 'give s 6' --cmd 'impulse 1' --cmd 'agent_sleep 5 impulse 2'"
      "nails|e1m1|--cmd 'give 4' --cmd 'give n 77' --cmd 'impulse 4' --cmd 'give h 61'"
      "axe|e1m1|--cmd 'impulse 1'"
      "armour|e1m1|$(taken 688 480 104 480 -352 88)"
      "armour2|e1m1|$(taken 1312 1048 -406 480 -352 88)"
      "armour3|dm3|$(taken 256 -704 329 256 -600 329)"
      "quad|e1m1|$(taken 544 2480 -86 480 -352 88)"
      "suit|e1m1|$(taken 712 2040 -406 480 -352 88)"
      "ring|dm3|$(taken 240 -32 58 256 -600 329)"
      "shield|dm3|$(taken 1008 800 -294 256 -600 329)"
    )
    ;;
  q2)
    dir="$into/quake2" folder=baseq2 lab=se-q2-hud
    bare="agent_hud 0;crosshair 0"
    moments=(
      "start|base1|"
      "shotgun|base1|--weapon shotgun --cmd 'give shells 25'"
      "low|base1|--cmd 'give health 18'"
      "armour|base1|--cmd 'give combat armor'"
      "rail|base1|--weapon railgun --cmd 'give slugs 7'"
      "quad|base1|--cmd 'give quad damage' --cmd 'use quad damage'"
      "inventory|base1|--cmd 'give shotgun' --cmd 'give railgun' --cmd inven"
      "help|base1|--cmd help"
    )
    ;;
  q3)
    dir="$into/quake3" folder=baseq3 lab=se-q3-hud
    bare="cg_draw2D 0"
    moments=(
      "start|q3dm1|"
      "rockets|q3dm1|--weapon rocketlauncher"
      "armour|q3dm1|--cmd 'give armor'"
      "quad|q3dm1|--cmd 'give Quad Damage'"
      "holdable|q3dm1|--cmd 'give Medkit'"
      "flags|q3ctf1|--gametype 4 --cmd 'team blue'"
      "watching|q3dm1|--cmd 'team spectator'"
    )
    ;;
  *) say "--game=$game is not q1, q2 or q3"; exit 2 ;;
esac
labs="$root/build/$preset/labs"
[[ -x "$labs" ]] || { say "no $labs; next: make build PRESET=$preset"; exit 2; }
[[ -d "$install/$folder" ]] ||
  { say "no $install/$folder; next: point --install at the folder that holds $folder/"; exit 2; }
((keep)) || [[ -x "$dir/tools/agentshot.py" ]] ||
  { say "no $dir/tools/agentshot.py; next: the classic-compare skill's setup"; exit 2; }
out="${out:-$root/build/original-hud/$game}"
mkdir -p "$out/original"
out="$(cd "$out" && pwd)"
export ASAN_OPTIONS="${ASAN_OPTIONS:-detect_leaks=0}"

# Frames: the world stands still a few after kSettle; the frame with the HUD is kept at kWith, the
# HUD goes at kBare, and the tool's own picture at the end of its bench is the bare one.
kSettle=60 kWith=75 kBare=80 kBench=40

shoot() {
  local name="$1" map="$2" flags="$3" args=() more=() shots
  shots="$(mktemp -d /tmp/hud.XXXXXX)"  # short: the first game cuts a path at 128 characters
  eval "more=($flags)"  # the table above, never a caller's text
  args=(--map "$map" --settle "$kSettle" --bench "$kBench" --pause --fixed "${more[@]}")
  if [[ -n "$bare" ]]; then
    args+=(--cmd "agent_sleep $kWith agent_capture $shots/with.png $shots/with.json"
           --cmd "agent_sleep $kBare \"$bare\"" --out "$shots/bare")
  else
    args+=(--out "$shots/with")
  fi
  rm -f "$out/original/$name".* "$out/original/$name-bare.png"
  if ! (cd "$dir" && python3 tools/agentshot.py "${args[@]}") >"$out/original/$name.log" 2>&1 ||
    [[ ! -s "$shots/with.png" || ! -s "$shots/with.json" ]]; then
    say "$name: no picture from the original; next: read $out/original/$name.log"
    rm -rf "$shots"
    return 1
  fi
  mv "$shots/with.png" "$out/original/$name.png"
  mv "$shots/with.json" "$out/original/$name.json"
  # The console lines that staged it, for a lab whose own server runs the same ones.
  : >"$out/original/$name.cmds"
  local at
  for ((at = 0; at < ${#more[@]}; at += 2)); do
    case "${more[at]}" in
      --cmd) echo "${more[at + 1]}" ;;
      --weapon) echo "weapon ${more[at + 1]}" ;;
    esac
  done >>"$out/original/$name.cmds"
  [[ -z "$bare" ]] || mv "$shots/bare.png" "$out/original/$name-bare.png"
  rm -rf "$shots"
}

failed=0
if ((!keep)); then
  for row in "${moments[@]}"; do
    IFS='|' read -r name map flags <<<"$row"
    [[ -z "$only" || ",$only," == *",$name,"* ]] || continue
    shoot "$name" "$map" "$flags" || failed=1
  done
fi
"$labs" "$lab" --install="$install" --original="$out/original" --out="$out/previews" "${extra[@]}" ||
  failed=1
say "ours beside the original's, moment by moment: $out/previews/$lab/index.md"
exit "$failed"
