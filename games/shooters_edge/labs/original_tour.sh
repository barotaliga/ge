#!/usr/bin/env bash
# A CLASSIC GAME'S MAPS HELD TO THE ORIGINAL FROM MANY SPOTS, in one command: the spots are picked
# from each map (the `se-map-tour` lab, map_tour.hpp), the original game is walked from one to the
# next in ONE START A MAP by its own agent tool (tools/agentshot.py in the checkout beside this
# one), a picture and its state kept at each, and ours are drawn from the same eyes and scored.
# Both sides show the map alone: no doors, no things, no weapon, no status bar. The player flies
# (`noclip`), so a spot in the air stays one, and nothing hurts or notices him.
#
# usage: original_tour.sh --game=q1|q2|q3|rtcw --install=<folder> --maps=<a,b> [--views=8]
#                         [--renderer=gl|soft] [--out=<folder>] [--preset=debug] [--keep]
#                         [-- <more lab flags>]
#   --install   the folder that holds the game's own folder of packs (id1, baseq2, baseq3, main);
#               give ours the same packs the original's checkout holds
#   --renderer  q1 and q2: which of the original's two renderers, and ours in that look (gl)
#   --keep      the original's pictures already in <out> stand: draw and score ours alone
# The original's checkout is beside this one ($GE_ORIGINALS moves it), built, with the packs in its
# game folder (the classic-compare skill). rtcw's mp_* maps run its multiplayer program.
# Writes <out>/spots/, <out>/original/<map>-<n>.png and .json, and the report under
# <out>/previews/se-map-tour/ (index.md: every view, the worst first). Exit 1 when a map failed.
#
# ge:summary Classic maps held to the original from many spots: pick, walk the original, score ours
# ge:keywords original-tour map-tour tour many-spots original compare-original classic-compare
# ge:keywords agentshot setpos agent_capture one-start-a-map se-map-tour worst-first
# ge:skill classic-compare
set -euo pipefail

say() { echo "original_tour: $*" >&2; }
game="" install="" maps="" views=8 renderer=gl out="" preset=debug keep=0 extra=()
while (($#)); do
  case "$1" in
    --game=*) game="${1#*=}" ;;
    --install=*) install="${1#*=}" ;;
    --maps=*) maps="${1#*=}" ;;
    --views=*) views="${1#*=}" ;;
    --renderer=*) renderer="${1#*=}" ;;
    --out=*) out="${1#*=}" ;;
    --preset=*) preset="${1#*=}" ;;
    --keep) keep=1 ;;
    --) shift; extra=("$@"); break ;;
    *) say "unknown argument $1; next: see the usage at the top of this script"; exit 2 ;;
  esac
  shift
done
[[ -n "$game" && -n "$install" && -n "$maps" ]] ||
  { say "--game, --install and --maps are needed; next: see the usage at the top of this script"; exit 2; }
root="$(git -C "$(dirname "$0")" rev-parse --show-toplevel)"
into="${GE_ORIGINALS:-$(dirname "$root")}"

# EACH ORIGINAL AS DATA: its checkout, its game folder there, and its console's words for hiding
# the weapon in hand. The rest (`setpos`, `noclip`, `r_drawentities`, the agent tools) they share.
# `wipe`: the setting that clears the frame to one loud colour. A game that never clears its frame
# leaves the LAST spot's picture where a map has nothing to draw (the side of a pillar no player
# sees), and that reads as a wall ours lacks. It is on for the first frames at each spot, and the
# lab then paints that colour black (`--holes`), as the frame is on a fresh start.
tool=() words=("r_drawentities 0") wipe=""
case "$game" in
  q1) dir="$into/quake"; folder=id1; words+=("r_drawviewmodel 0"); tool=(--renderer "$renderer") ;;
  q2) dir="$into/quake2"; folder=baseq2; words+=("cl_gun 0"); tool=(--renderer "$renderer") ;;
  q3) dir="$into/quake3"; folder=baseq3; words+=("cg_drawGun 0"); wipe=r_clear ;;
  rtcw) dir="$into/rtcw"; folder=main; words+=("cg_drawGun 0" "cg_coronas 0"); wipe=r_clear ;;
  *) say "--game=$game is not q1, q2, q3 or rtcw"; exit 2 ;;
esac
labs="$root/build/$preset/labs"
[[ -x "$labs" ]] || { say "no $labs; next: make build PRESET=$preset"; exit 2; }
[[ -d "$install/$folder" ]] || { say "no $install/$folder; next: point --install at the folder that holds $folder/"; exit 2; }
if ((!keep)); then
  [[ -x "$dir/tools/agentshot.py" ]] || { say "no $dir/tools/agentshot.py; next: the classic-compare skill's setup"; exit 2; }
  compgen -G "$dir/$folder/*.pak" >/dev/null || compgen -G "$dir/$folder/*.pk3" >/dev/null ||
    { say "$dir/$folder holds no packs; next: link $install/$folder's there (git ignores them)"; exit 2; }
fi
out="${out:-$root/build/map-tour/$game}"
mkdir -p "$out/spots" "$out/original"
out="$(cd "$out" && pwd)"
export ASAN_OPTIONS="${ASAN_OPTIONS:-detect_leaks=0}"

# A campaign map opens with a scene its own camera films, up to two minutes long, and the player's
# eye is the camera's until it is over: it is run through at speed first (140 s in these frames).
kOpening=700
kWipe=20    # frames at a spot drawn over the wipe, ending well before its picture
kFrames=40  # the original's frames from a spot asked for to its picture: two of its server's steps

# One map: a config file a spot, each going on to the next, in the original's game folder (its
# root: the first game's free pack lets no path with a folder in it be opened).
walk() {
  local map="$1" spots=() next=1 n opening=0 name pose shots args status start words_of
  mapfile -t spots <"$out/spots/$map.spots"
  [[ "$game" == rtcw && "$map" != mp_* ]] && opening=$kOpening
  rm -f "$out/original/$map"-*.png "$out/original/$map"-*.json "$out/original/$map.log"
  # A spot the original itself stops at is left out, and it is started again at the one after.
  while ((next <= ${#spots[@]})); do
    shots="$(mktemp -d /tmp/tour.XXXXXX)"  # short: the first game cuts a path at 128 characters
    for ((n = next; n <= ${#spots[@]}; ++n)); do
      read -r name pose <<<"${spots[n - 1]}"
      printf '%s\n' "setpos $pose 0" "agent_sleep $kFrames exec ge_shot$n.cfg" \
        >"$dir/$folder/ge_spot$n.cfg"
      [[ -z "$wipe" ]] ||
        printf '%s\n' "$wipe 1" "agent_sleep $kWipe $wipe 0" >>"$dir/$folder/ge_spot$n.cfg"
      printf '%s\n' "agent_capture $shots/$name.png $shots/$name.json" \
        "agent_sleep 2 exec ge_spot$((n + 1)).cfg" >"$dir/$folder/ge_shot$n.cfg"
    done
    echo "echo tour done" >"$dir/$folder/ge_spot$n.cfg"
    printf '%s\n' "timescale 1" "agent_sleep 5 exec ge_spot$next.cfg" >"$dir/$folder/ge_spot0.cfg"
    args=(--map "$map" --nohud --fixed --timeout 180 --bench 2 --out "$shots/run"
          --settle $((opening + (n - next) * (kFrames + 4) + 30)) "${tool[@]}")
    [[ "$game" == rtcw && "$map" == mp_* ]] && args+=(--mp)
    words_of=("${words[@]}" noclip) start="exec ge_spot0.cfg"
    ((opening)) && words_of+=("timescale 20") start="agent_sleep $opening $start"
    for name in "${words_of[@]}" "$start"; do args+=(--cmd "$name"); done
    status=0
    (cd "$dir" && python3 tools/agentshot.py "${args[@]}") >>"$out/original/$map.log" 2>&1 || status=$?
    rm -f "$dir/$folder"/ge_spot*.cfg "$dir/$folder"/ge_shot*.cfg
    cat "$shots"/run.log >>"$out/original/$map.log" 2>/dev/null || true  # what the game itself said
    rm -f "$shots"/run.*
    mv "$shots"/*.png "$shots"/*.json "$out/original/" 2>/dev/null || true
    rm -rf "$shots"
    while ((next <= ${#spots[@]})) && [[ -s "$out/original/${spots[next - 1]%% *}.png" ]]; do ((++next)); done
    ((next > ${#spots[@]})) && break
    say "${spots[next - 1]%% *} left out: the original stopped there (exit $status; $out/original/$map.log)"
    ((++next))
  done
  if ! compgen -G "$out/original/$map-*.png" >/dev/null; then
    say "$map: no picture from the original; next: read $out/original/$map.log"
    return 1
  fi
}

failed=0
if ((!keep)); then
  "$labs" se-map-tour --quiet --game="$game" --install="$install" --maps="$maps" --views="$views" \
    --plan="$out/spots" --out="$out/plan"
  IFS=',' read -r -a each <<<"$maps"
  for map in "${each[@]}"; do walk "$map" || failed=1; done
  [[ -z "$wipe" ]] ||
    "$labs" se-map-tour --holes="$out/original" --maps="$maps" --out="$out/holes" || failed=1
fi

case "$game" in
  q1 | q2)
    "$labs" se-map-tour --game="$game" --install="$install" --maps="$maps" --orig="$out/original" \
      --cvars="vid_ref $renderer" --out="$out/previews" "${extra[@]}" || failed=1
    ;;
  *)  # a game its own world lab draws, a map a run; then every report's scores in one table
    reports=()
    for map in ${maps//,/ }; do
      own=(se-rtcw-world --content="$install" --looks=classic)
      [[ "$game" == q3 ]] && own=(se-q3-world --basedir="$install" --look=classic
        --rules=0 --movers=0)
      "$labs" "${own[@]}" --quiet --map="$map" --orig="$out/original" --out="$out/previews/$map" &
      reports+=("$out/previews/$map/${own[0]}")
      ((${#reports[@]} % 3)) || wait
    done
    wait  # a map that failed has no report, which the table below says
    "$labs" se-map-tour --scores="$(IFS=','; echo "${reports[*]}")" \
      --orig="$out/original" --maps="$maps" --out="$out/previews" "${extra[@]}" || failed=1
    ;;
esac
say "the scores, worst first: $out/previews/se-map-tour/index.md"
exit "$failed"
