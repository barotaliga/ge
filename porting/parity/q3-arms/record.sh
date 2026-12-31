#!/usr/bin/env bash
# Writes (or with --check only compares) tests/golden/classic_q3_arms.txt from the reference's own
# weapon, damage and item code (porting/parity/q3-arms/README.md): builds the oracle module
# (build.sh), builds the recorder against this checkout's build tree, and runs it.
#
#   porting/parity/q3-arms/record.sh [--check] [REFERENCE_CHECKOUT]
#
# PRESET (default debug) names the build tree, which must hold a finished build (`make build`).
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
root="$(cd "$here/../../.." && pwd)"
preset="${PRESET:-debug}"
build="$root/build/$preset"
out="$root/build/parity/q3-arms"
flags=()
ref=""
for a in "$@"; do
  case "$a" in
    --check) flags+=("$a") ;;
    *) ref="$a" ;;
  esac
done
if [ ! -f "$build/compile_commands.json" ] || [ ! -f "$build/games/shooters_edge/classic/libge_classic.a" ]; then
  echo "record.sh: no finished build in $build; next: make build PRESET=$preset, then run this again" >&2
  exit 2
fi
"$here/build.sh" ${ref:+"$ref"} "$out"

# The recorder, compiled exactly as the build tree compiles the cases (its floating-point flags
# are the point), and linked against that tree's libraries.
cxx="$(node -e '
  const cc = JSON.parse(require("fs").readFileSync(process.argv[1], "utf8"));
  const e = cc.find((c) => c.file.endsWith("/games/shooters_edge/games/q3/defs/q3_arms_cases.cpp"));
  if (!e) process.exit(1);
  process.stdout.write(e.command.replace(/ -o \S+ -c \S+$/, ""));
' "$build/compile_commands.json")" || {
  echo "record.sh: $build/compile_commands.json has no games/shooters_edge/games/q3/defs/q3_arms_cases.cpp; next: make build" >&2
  exit 2
}
# shellcheck disable=SC2086
(cd "$build" && $cxx -c "$here/recorder.cpp" -o "$out/recorder.o")
san=()
case "$cxx" in *-fsanitize=*) san=(-fsanitize=address,undefined) ;; esac
c++ "${san[@]}" "$out/recorder.o" -Wl,--start-group "$build/games/shooters_edge/classic/libge_classic.a" \
  "$build/kits/bsp/libge_brush.a" "$build/kits/quakec/libge_progs.a" \
  "$build/genres/shooter/libge_shooter.a" "$build/libge_core.a" -Wl,--end-group \
  -o "$out/q3_arms_recorder"
"$out/q3_arms_recorder" "$out/harness.qvm" "$root/tests/golden/classic_q3_arms.txt" "${flags[@]}"
