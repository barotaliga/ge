#!/usr/bin/env bash
# Writes (or with --check only compares) tests/golden/rtcw_move_<release>.txt from the reference's
# own move (porting/parity/rtcw-move/README.md): builds the oracle library (build.sh), builds the
# recorder against this checkout's build tree, and runs it, for both releases unless one is named.
# `hands` writes tests/golden/rtcw_hands_sp.txt from the single player weapon step alone,
# `hands-mp` tests/golden/rtcw_hands_mp.txt from the multiplayer one.
#
#   porting/parity/rtcw-move/record.sh [sp|mp|hands|hands-mp] [--check] [--every=N] [REFERENCE_CHECKOUT]
#
# PRESET (default debug) names the build tree, which must hold a built ge_classic.
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
root="$(cd "$here/../../.." && pwd)"
preset="${PRESET:-debug}"
build="$root/build/$preset"
out="$root/build/parity/rtcw-move"
flags=()
releases=()
ref=""
for a in "$@"; do
  case "$a" in
    sp | mp | hands | hands-mp) releases+=("$a") ;;
    --check | --every=*) flags+=("$a") ;;
    *) ref="$a" ;;
  esac
done
[ ${#releases[@]} -eq 0 ] && releases=(sp mp)
lib="$build/games/shooters_edge/classic/libge_classic.a"
if [ ! -f "$build/compile_commands.json" ] || [ ! -f "$lib" ]; then
  echo "record.sh: no built ge_classic in $build; next: cmake --build build/$preset --target ge_classic" >&2
  exit 2
fi
# The recorder, compiled as the build tree compiles the scenarios, linked against its libraries.
cxx="$(node -e '
  const cc = JSON.parse(require("fs").readFileSync(process.argv[1], "utf8"));
  const e = cc.find((c) => c.file.endsWith("/games/shooters_edge/games/rtcw/defs/rtcw_move_scenarios.cpp"));
  if (!e) process.exit(1);
  process.stdout.write(e.command.replace(/ -o \S+ -c \S+$/, ""));
' "$build/compile_commands.json")" || {
  echo "record.sh: $build/compile_commands.json has no rtcw_move_scenarios.cpp; next: cmake --preset $preset" >&2
  exit 2
}
mkdir -p "$out"
# shellcheck disable=SC2086
(cd "$build" && $cxx "-I$here" -c "$here/recorder.cpp" -o "$out/recorder.o")
san=()
case "$cxx" in *-fsanitize=*) san=(-fsanitize=address,undefined) ;; esac
libs=()
for l in games/shooters_edge/classic/libge_classic.a kits/gen3/libge_gen3.a kits/bsp/libge_brush.a \
  genres/shooter/libge_shooter.a libge_core.a; do
  [ -f "$build/$l" ] && libs+=("$build/$l")
done
c++ "${san[@]}" "$out/recorder.o" -Wl,--start-group "${libs[@]}" -Wl,--end-group -ldl \
  -o "$out/rtcw_move_recorder"
status=0
for r in "${releases[@]}"; do
  lib_release="$r"
  golden="$root/tests/golden/rtcw_move_$r.txt"
  if [ "$r" = hands ]; then
    lib_release=sp
    golden="$root/tests/golden/rtcw_hands_sp.txt"
  elif [ "$r" = hands-mp ]; then
    lib_release=mp
    golden="$root/tests/golden/rtcw_hands_mp.txt"
  fi
  "$here/build.sh" "$lib_release" "${ref:-$root/../rtcw}" "$out" >/dev/null
  "$out/rtcw_move_recorder" "$r" "$out/$lib_release/harness.so" "$golden" "${flags[@]}" ||
    status=$?
done
exit $status
