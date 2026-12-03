#!/usr/bin/env bash
# Writes (or with --check only compares) tests/golden/shooters_edge_q3_game.txt
# (porting/parity/q3-game/README.md): builds the oracle module (build.sh), builds the recorder
# against this checkout's build tree, and plays every recorded match on our rules and on the
# oracle side by side, every step compared.
#
#   porting/parity/q3-game/record.sh [--check] [--only=NAME] [--trace] [REFERENCE_CHECKOUT]
#
# PRESET (default debug) names the build tree, which must hold a finished build (`make build`).
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
root="$(cd "$here/../../.." && pwd)"
preset="${PRESET:-debug}"
build="$root/build/$preset"
out="$root/build/parity/q3-game"
flags=()
ref=""
for a in "$@"; do
  case "$a" in
    --check | --only=* | --trace) flags+=("$a") ;;
    *) ref="$a" ;;
  esac
done
test_src="tests/shooters_edge_q3_scenarios_test.cpp"
if [ ! -f "$build/compile_commands.json" ]; then
  echo "record.sh: no finished build in $build; next: make build PRESET=$preset, then run this again" >&2
  exit 2
fi
mkdir -p "$out"
module="$("$here/build.sh" ${ref:+"$ref"} 2>"$out/module.log")" || {
  tail -20 "$out/module.log" >&2
  echo "record.sh: the oracle module did not build; next: read the lines above ($out/module.log)," \
    "check the reference checkout is beside this one or pass its path" >&2
  exit 2
}

# The recorder, compiled as the build tree compiles the rules' own test and linked as that test
# is, the recorder's object in the test's place.
cxx="$(node -e '
  const cc = JSON.parse(require("fs").readFileSync(process.argv[1], "utf8"));
  const e = cc.find((c) => c.file.endsWith("/" + process.argv[2]));
  if (!e) process.exit(1);
  process.stdout.write(e.command.replace(/ -o \S+ -c \S+$/, ""));
' "$build/compile_commands.json" "$test_src")" || {
  echo "record.sh: $build/compile_commands.json has no $test_src; next: make build" >&2
  exit 2
}
(cd "$build" && eval "$cxx -c '$here/recorder.cpp' -o '$out/recorder.o'")
cmake --build "$build" --target shooters_edge_q3_scenarios_test >"$out/build.log" 2>&1 || {
  grep -E -A8 "error|FAILED" "$out/build.log" | head -60 >&2
  echo "record.sh: the build tree does not build; next: fix the errors above ($out/build.log)" >&2
  exit 2
}
link="$(ninja -C "$build" -t commands tests/shooters_edge_q3_scenarios_test | tail -1 |
  sed -e 's# && :$##' -e 's#^: && ##' -e 's#[^ ]*ge_test_main\.dir/main\.cpp\.o##' \
    -e "s#[^ ]*shooters_edge_q3_scenarios_test\\.cpp\\.o#$out/recorder.o#" \
    -e "s#-o tests/shooters_edge_q3_scenarios_test#-o $out/q3_game_recorder#")"
(cd "$build" && eval "$link")
"$out/q3_game_recorder" "$module" "$root/tests/golden/shooters_edge_q3_game.txt" "${flags[@]}"
