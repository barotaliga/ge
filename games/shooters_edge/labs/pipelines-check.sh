#!/usr/bin/env bash
# EVERY PIPELINE OF EVERY WORLD SHOOTER'S EDGE DRAWS, MADE ON THIS MACHINE'S GPU: the labs that
# load a world are run once a look (the modern frame, the OpenGL look, the software look, Quake
# III Arena's classic picture and its modern frame), and every pipeline or shader the GPU's own
# compiler refused is printed with the world and the look it belongs to. What `make
# shaders-check` cannot see: it compiles the text with Tint, and a fault in a GPU's own compiler
# (Apple's, behind Metal) shows only when the pipeline is made there. Run it on Apple silicon
# after a shader changes (docs/goals/M75.md).
#
# usage: games/shooters_edge/labs/pipelines-check.sh [--preset=release] [--q1=<dir>] [--q2=<dir>]
#                                                    [--q3=<dir>]
#   --preset  the build whose `labs` is run (it is built first)
#   --q1      a Quake game folder (the one holding pak0.pak): its e1m1 beside the built-in maps
#   --q2      a Quake II game folder (baseq2): its base1
#   --q3      a Quake III Arena install (the folder holding baseq3): its q3dm6
# With no folder, the maps built here stand for each family (what a checkout has).
# Exit 0 when every pipeline was made, 1 when one was refused, 2 when nothing could be run.
#
# ge:summary Every world's pipelines made on this GPU a look at a time; the refused ones printed
# ge:keywords pipelines-check pipeline metal apple-silicon gpu-compiler world-looks shader-fault
# ge:keywords needs-mac every-pipeline
# ge:skill gpu
set -uo pipefail

preset=release q1="" q2="" q3=""
for a in "$@"; do
  case "$a" in
    --preset=*) preset="${a#*=}" ;;
    --q1=*) q1="${a#*=}" ;;
    --q2=*) q2="${a#*=}" ;;
    --q3=*) q3="${a#*=}" ;;
    *)
      echo "pipelines-check: unknown argument $a; next: see the usage at the top of this script" >&2
      exit 2
      ;;
  esac
done
root="$(git rev-parse --show-toplevel)"
cd "$root" || exit 2
cmake --build --preset "$preset" --target labs >/dev/null 2>&1 || {
  echo "pipelines-check: the labs did not build; next: cmake --build --preset $preset --target labs" >&2
  exit 2
}
labs="$root/build/$preset/labs"
out="$(mktemp -d -t pipelines.XXXXXX)"
soft='r_quality 0; vid_ref soft' gl='r_quality 0; vid_ref gl' modern='r_quality 10'

runs=0 red=0 adapter=""
# One world in one look: its name, then the lab and its flags.
world() {
  local name="$1" log="$out/run-$runs.log" status=0 refused
  shift
  runs=$((runs + 1))
  "$labs" "$@" --quiet --out="$out/previews" >"$log" 2>&1 || status=$?
  [[ -z "$adapter" ]] &&
    adapter="$(sed -n 's/.*gpu: adapter \(.*\) \/ features.*/\1/p' "$log" | head -1)"
  refused="$(grep -E "gpu: (render|compute) pipeline '.*' failed|gpu: shader |gpu: pipeline '" "$log")"
  if [[ -n "$refused" || $status -ne 0 ]]; then
    red=$((red + 1))
    printf 'FAIL  %s\n' "$name"
    [[ -n "$refused" ]] && printf '%s\n' "$refused" | sed 's/^ *\[[a-z]*\] */      /'
    [[ -z "$refused" ]] && printf '      the lab ended %s with no pipeline named: %s\n' "$status" "$log"
  else
    printf 'ok    %s\n' "$name"
  fi
}

world "the brush world, every set of its pipelines (built-in map)" gpu-bsp --width=160 --looks=all
world "the window's frame, built-in halls" se-client --smoke
world "Quake III Arena, classic picture and modern frame (built-in set)" \
  se-q3-world --width=160 --height=120 --views=1 --things=2 --look=both
if [[ -n "$q1" ]]; then
  for look in soft gl modern; do
    world "Quake e1m1, $look" se-client --size=480,270 --game="$q1" --map=e1m1 --cvars="${!look}"
  done
fi
if [[ -n "$q2" ]]; then
  for look in soft gl modern; do
    world "Quake II base1, $look" \
      se-client --size=480,270 --game="$q2" --map=base1 --cvars="${!look}"
  done
fi
if [[ -n "$q3" ]]; then
  world "Quake III Arena q3dm6, classic picture and modern frame" \
    se-q3-world --basedir="$q3" --map=q3dm6 --views=1 --things=2 --look=both
fi

echo "pipelines-check: ${adapter:-no GPU adapter named}"
if [[ $red -ne 0 ]]; then
  echo "pipelines-check: $red of $runs worlds did not come up whole; next: read the lines above, and each run's log in $out"
  exit 1
fi
echo "pipelines-check: every pipeline of $runs worlds was made"
