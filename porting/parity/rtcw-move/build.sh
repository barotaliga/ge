#!/usr/bin/env bash
# Builds the move's oracle library (porting/parity/rtcw-move/README.md): the reference checkout's
# move, item and animation tables and math with harness.c, compiled natively with the flags the
# reference's own build uses for its game modules, the floating-point contraction off. harness.c
# includes the move's own file (bg_pmove.c), so its weapon step can be run alone.
#
#   porting/parity/rtcw-move/build.sh [sp|mp] [REFERENCE_CHECKOUT] [OUT_DIR]
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
root="$(cd "$here/../../.." && pwd)"
release="${1:-sp}"
ref="${2:-$root/../rtcw}"
out="${3:-$root/build/parity/rtcw-move}"
case "$release" in
  sp) src="$ref/RTCW-SP/src/game"; defs=() ;;
  mp) src="$ref/RTCW-MP/src/game"; defs=(-DRTCW_MP) ;;
  *) echo "build.sh: the release is sp or mp, not $release" >&2; exit 2 ;;
esac
mkdir -p "$out/$release"
flags=(-O1 -fPIC -fvisibility=hidden -fsigned-char -fno-strict-aliasing -ffp-contract=off
  -fno-builtin -fno-fast-math -w -DGAMEDLL "${defs[@]}" "-I$src" "-I$here"
  -include "$here/float_pi.h")
objs=()
for f in "$here/harness.c" "$src/bg_slidemove.c" "$src/bg_misc.c" \
  "$src/bg_animation.c" "$src/q_math.c" "$src/q_shared.c"; do
  o="$out/$release/$(basename "${f%.c}").o"
  cc "${flags[@]}" -c "$f" -o "$o"
  objs+=("$o")
done
cc -shared -o "$out/$release/harness.so" "${objs[@]}" -lm
ls -l "$out/$release/harness.so"
