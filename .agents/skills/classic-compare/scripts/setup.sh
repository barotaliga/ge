#!/usr/bin/env bash
# SET UP THE ORIGINAL GAMES beside this checkout for the classic-compare skill: each original's
# repository cloned (once), its build's packages installed on Linux, the engine built, and the
# player's own packs copied into its game folder (git-ignored there; never committed anywhere).
#
# usage: setup.sh [--q1-paks=<dir with pak0.pak, pak1.pak>] [--q2-paks=<dir with baseq2's paks>]
#                 [--into=<dir>]   (default: the folder above this checkout, or $GE_ORIGINALS)
#   In the cloud container the packs are in the project's shared folder (paks/quake1,
#   paks/quake2/full/baseq2); on a desktop, the player's own install.
#
# ge:summary The classic-compare skill's setup: the original games cloned, built and given packs
# ge:keywords classic-compare original vanilla setup clone build paks agentshot
# ge:skill classic-compare
set -euo pipefail

root="$(git rev-parse --show-toplevel)"
into="${GE_ORIGINALS:-$(dirname "$root")}"
q1_paks="" q2_paks=""
for a in "$@"; do
  case "$a" in
    --q1-paks=*) q1_paks="${a#*=}" ;;
    --q2-paks=*) q2_paks="${a#*=}" ;;
    --into=*) into="${a#*=}" ;;
    *) echo "setup.sh: unknown argument $a; next: see the usage at the top of this script" >&2; exit 2 ;;
  esac
done

if [[ "$(uname -s)" == Linux ]] && ! pkg-config --exists sdl2 2>/dev/null; then
  echo "setup.sh: installing the originals' build packages (SDL2, SDL2_mixer, zlib, GL, a virtual display)"
  sudo apt-get install -y -q libsdl2-dev libsdl2-mixer-dev zlib1g-dev libgl-dev xvfb >/dev/null
fi

for game in quake quake2; do
  dir="$into/$game"
  if [[ ! -d "$dir/.git" ]]; then
    git clone -q "https://github.com/niclaslindstedt/$game.git" "$dir"
  fi
  echo "setup.sh: building $dir"
  make -s -C "$dir" >/dev/null
  # The QuakeWorld client, for client recordings (.qwd) played by the original program.
  if [[ "$game" == quake ]] && grep -q '^qwcl:' "$dir/Makefile"; then make -s -C "$dir" qwcl >/dev/null; fi
done

copy_paks() {  # <from> <to>
  [[ -n "$1" ]] || return 0
  [[ -d "$1" ]] || { echo "setup.sh: no folder $1; next: pass the folder that holds the packs" >&2; exit 2; }
  mkdir -p "$2"
  cp -p "$1"/pak*.pak "$2"/
  [[ -d "$1/players" ]] && cp -rp "$1/players" "$2"/
  echo "setup.sh: packs from $1 -> $2"
}
copy_paks "$q1_paks" "$into/quake/id1"
[[ -n "$q1_paks" && ! -f "$into/quake/id1/default.cfg" ]] && cp "$into/quake/config/default.cfg" "$into/quake/id1/"
copy_paks "$q2_paks" "$into/quake2/baseq2"
echo "setup.sh: ready; next: scripts/compare.sh <scenario>"
